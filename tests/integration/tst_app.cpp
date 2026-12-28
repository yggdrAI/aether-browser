// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Runs the real browser against a local web server and works it with real
// mouse and key events. Set AETHER_SHOTS to a directory to keep screenshots.
#include "App.h"
#include "TestPages.h"
#include "WebServer.h"
#include "browser/TabModel.h"
#include "browser/BrowserWindow.h"
#include "browser/Library.h"
#include "browser/Shortcuts.h"
#include "downloads/Downloads.h"
#include "performance/ResourceMonitor.h"
#include "platform/Network.h"
#include "platform/Vault.h"
#include "browser/Assistant.h"
#include "privacy/FilterLists.h"
#include "privacy/Shield.h"
#include "privacy/SiteRules.h"
#include "storage/Settings.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QImage>
#include <QJsonDocument>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQmlPropertyMap>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include <signal.h>

using namespace Qt::StringLiterals;

static QStringList warnings;
static QtMessageHandler previousHandler;

class TestApp : public QObject
{
    Q_OBJECT
    WebServer server;
    std::unique_ptr<App> app;
    QQuickWindow *win = nullptr;
    std::unique_ptr<QQmlPropertyMap> probe{QQmlPropertyMap::create()}; // answers of scripts that run in a page

    QHash<QObject *, QQmlContext *> m_contexts;
    QVariant js(const QString &code, QObject *on = nullptr)
    {
        QObject *o = on ? on : win;
        // The context lives as long as its window: page callbacks arrive later.
        QQmlContext *&context = m_contexts[o];
        if (!context) {
            context = new QQmlContext(qmlContext(o), o);
            context->setContextProperty(u"probe"_s, probe.get());
            connect(o, &QObject::destroyed, this, [this, o] { m_contexts.remove(o); });
        }
        QQmlExpression e(context, o, code);
        const QVariant v = e.evaluate();
        if (e.hasError())
            qWarning().noquote() << "expression failed:" << code << e.error().toString();
        return v;
    }
    // Runs script in the page of the current tab.
    QVariant page(const QString &code)
    {
        static int n = 0;
        const QString mark = QString::number(++n);
        js(u"currentTab.view.runJavaScript(\"(()=>{const r=(\" + %1 + \");return JSON.stringify([%2,r])})()\", r => probe.answer = r ?? \"\")"_s
               .arg(QString::fromUtf8(QJsonDocument(QJsonArray{code}).toJson(QJsonDocument::Compact)).sliced(1).chopped(1), mark));
        for (int i = 0; i < 100; ++i) {
            const auto a = QJsonDocument::fromJson(probe->value(u"answer"_s).toString().toUtf8()).array();
            if (a.size() == 2 && a[0].toInt() == n)
                return a[1].toVariant();
            QTest::qWait(30);
        }
        return u"<no answer>"_s;
    }
    TabModel *tabs(QQuickWindow *w = nullptr) { return js(u"browser.tabs"_s, w ? w : win).value<TabModel *>(); }
    bool loaded(const QString &title)
    {
        if (QTest::qWaitFor([&] { return js(u"currentTab?.title === %1 && !currentTab.loading"_s.arg(u'"' + title + u'"')).toBool(); }, 6000))
            return true;
        qWarning().noquote() << "waited for" << title << "but tab is"
                             << js(u"JSON.stringify([currentId, currentTab?.title, currentTab?.url, currentTab?.loading, currentTab?.view?.loadProgress, currentTab?.problem, win.active])"_s).toString()
                             << "last requests" << server.seen.last(qMin(6, server.seen.size())).join(u' ');
        return false;
    }
    void go(const QString &hostAndPath) { js(u"go('%1')"_s.arg(server.url(hostAndPath))); }
    void shot(const char *name)
    {
        const QString dir = qEnvironmentVariable("AETHER_SHOTS");
        if (dir.isEmpty())
            return;
        QTest::qWait(450);
        win->grabWindow().save(dir + u'/' + QString::fromLatin1(name) + u".png");
    }
    void type(const QString &text)
    {
        for (const QChar c : text)
            QTest::keyClick(win, c.toLatin1());
    }
    QQuickItem *find(const QString &accessibleName, QQuickItem *in = nullptr)
    {
        QQuickItem *root = in ? in : win->contentItem();
        for (QQuickItem *c : root->childItems()) {
            if (!c->isVisible())
                continue;
            for (const char *p : {"text", "tip"})
                if (c->property(p).toString() == accessibleName && c->property("down").isValid())
                    return c;
            if (QQuickItem *f = find(accessibleName, c))
                return f;
        }
        return nullptr;
    }
    // A tab waits for the last answers of its page before it goes.
    void closeCurrent()
    {
        const int id = js(u"currentId"_s).toInt();
        js(u"closeTab(currentId)"_s);
        QTRY_VERIFY(!tabs()->get(id, u"url"_s).isValid() || js(u"currentId"_s).toInt() != id);
    }
    bool click(const QString &name)
    {
        QQuickItem *i = nullptr;
        if (!QTest::qWaitFor([&] { return (i = find(name)) != nullptr; }, 3000)) {
            qWarning().noquote() << "no control named" << name;
            return false;
        }
        QTest::mouseClick(win, Qt::LeftButton, {}, i->mapToScene({i->width() / 2, i->height() / 2}).toPoint());
        QTest::qWait(60);
        return true;
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Installed here because QtTest brings its own handler when it starts.
        previousHandler = qInstallMessageHandler([](QtMsgType t, const QMessageLogContext &c, const QString &m) {
            if (t == QtWarningMsg || t == QtCriticalMsg)
                warnings.append(QString::fromLatin1(c.category) + u": " + m);
            previousHandler(t, c, m);
        });
        const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(data + u"/filters");
        const auto put = [&](const QString &n, const QByteArray &t) { QFile f(data + u"/filters/" + n); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(t); };
        put(u"easylist.txt"_s, "||ads.test^\n||popads.test^$popup\n||bait.test^$document\n###fixed-ad\nnews.test##.promo\n##.generic-ad\n");
        put(u"easyprivacy.txt"_s, "||tracker.test^$third-party\n");
        put(u"ublock-filters.txt"_s, "news.test##+js(set, adsOn, false)\nnews.test##+js(set, player.one, undefined)\nnews.test##+js(set, player.two, undefined)\nnews.test##+js(set, player.three, undefined)\n");
        put(u"adguard-url-tracking.txt"_s, "$removeparam=utm_source\n");
        put(u"ublock-badware.txt"_s, "||fraud.test^$document\n");
        put(u"fanboy-social.txt"_s, "||social.test^\n");

        addTestPages(server);

        app = std::make_unique<App>(false);
        auto *s = app->part<Settings>();
        s->set(u"autoUpdateLists"_s, false);
        s->set(u"dnsMode"_s, u"system"_s); // tests stay offline
        s->set(u"downloadDir"_s, QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/dl");
        s->set(u"animations"_s, false);
        QVERIFY(app->start({}));
        QCOMPARE(app->windows().size(), 1);
        win = app->windows().first();
        win->resize(1360, 860);
        win->requestActivate();
        QVERIFY(QTest::qWaitForWindowExposed(win));
        QTRY_COMPARE(app->part<FilterLists>()->engines().size(), 4);
    }

    void init()
    {
        // Offscreen there is no window manager to hand the focus back.
        win->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(win));
    }

    void startsWithDashboard()
    {
        QCOMPARE(tabs()->count(), 1);
        QCOMPARE(js(u"currentTab.pageName"_s).toString(), u"newtab"_s);
        shot("newtab");
    }

    void typesAnAddressAndRenders()
    {
        QTest::keyClick(win, Qt::Key_L, Qt::ControlModifier);
        type(u"news.test:%1/"_s.arg(server.serverPort()));
        QTest::keyClick(win, Qt::Key_Return);
        QVERIFY(loaded(u"News"_s));
        // Real pixels from Chromium, not just a finished load.
        QVERIFY(QTest::qWaitFor([&] { return win->grabWindow().pixelColor(900, 600) == QColor(0x10, 0xc0, 0x40); }, 5000));
        shot("page");
    }

    void shieldWorksOnTheNetwork()
    {
        QTRY_VERIFY(server.seen.contains(u"cdn.test/lib.js"_s));
        QVERIFY(!server.seen.contains(u"ads.test/ad.js"_s));
        QVERIFY(!server.seen.contains(u"tracker.test/pixel.gif"_s));
        QCOMPARE(page(u"[window.inline,window.own,window.lib,window.ad]"_s).toList(), (QVariantList{1, 1, 1, QVariant::fromValue(nullptr)}));
        QVERIFY(server.requests[u"news.test/"_s].toLower().contains("sec-gpc: 1"));
        QVERIFY(!server.requests[u"news.test/"_s].contains("QtWebEngine"));
        auto *shield = app->part<Shield>();
        const QUrl url = js(u"currentTab.url"_s).toUrl();
        QCOMPARE(shield->report(url, false)[u"ads"_s].toInt(), 1);
        QCOMPARE(shield->report(url, false)[u"trackers"_s].toInt(), 1);
        const QString shown = u"['promo','generic-ad','keep'].map(c=>getComputedStyle(document.querySelector('.'+c)).display).join()"_s;
        QTRY_COMPARE(page(shown).toString(), u"none,none,block"_s);
    }

    void pagesAreProtected()
    {
        go(u"news.test/"_s);
        QVERIFY(loaded(u"News"_s));
        QCOMPARE(page(u"window.adsOn"_s), QVariant(false)); // scriptlet ran in the page itself
        QCOMPARE(page(u"JSON.stringify(window.player)"_s).toString(), u"{\"rest\":4}"_s); // several rules on one object
        const QString draw = u"(()=>{const c=document.createElement('canvas');c.width=c.height=64;const x=c.getContext('2d');x.fillStyle='#456';x.fillRect(0,0,64,64);return c.toDataURL()})()"_s;
        const QString here = page(draw).toString();
        QVERIFY(here.startsWith(u"data:image/png"));
        QCOMPARE(page(draw).toString(), here); // steady within a site
        QCOMPARE(page(u"navigator.hardwareConcurrency"_s).toInt(), 8);
        QCOMPARE(page(u"HTMLCanvasElement.prototype.toDataURL.toString()"_s).toString(), u"function toDataURL() { [native code] }"_s);
        go(u"cdn.test/three?utm_source=x&id=7"_s);
        QVERIFY(loaded(u"Three"_s));
        QCOMPARE(js(u"currentTab.url"_s).toUrl().query(), u"id=7"_s);
        QVERIFY(page(draw).toString() != here); // but different on another one
        // A link to another site: its scripts have to be there from the start.
        go(u"cdn.test/tonews"_s);
        QVERIFY(loaded(u"To news"_s));
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"(p => Qt.point(p.x, p.y))(currentTab.mapToItem(null, 60, 30))"_s).toPoint());
        QVERIFY(loaded(u"News"_s));
        QCOMPARE(page(u"window.adsAtStart"_s), QVariant(false));
        QCOMPARE(page(draw).toString(), here);
        QTRY_COMPARE(page(u"getComputedStyle(document.querySelector('.promo')).display"_s).toString(), u"none"_s);
        go(u"fraud.test/three"_s);
        QTRY_COMPARE(js(u"currentTab.problem?.kind ?? ''"_s).toString(), u"danger"_s);
        QVERIFY(!server.seen.contains(u"fraud.test/three"_s));
        shot("danger");
        QTest::qWait(150); // the page lays itself out
        QVERIFY(click(u"Open anyway"_s));
        QTRY_VERIFY(server.seen.contains(u"fraud.test/three"_s));
        QVERIFY(loaded(u"Three"_s));
    }

    void historyOutlivesTheView()
    {
        js(u"openTab('%1')"_s.arg(server.url(u"news.test/"_s)));
        QVERIFY(loaded(u"News"_s));
        go(u"cdn.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        go(u"cdn.test/three"_s);
        QVERIFY(loaded(u"Three"_s));
        QTRY_COMPARE(js(u"tabs.get(currentId, 'wholeTrail').back?.length ?? 0"_s).toInt(), 2);
        // As after a restart: the same tab without its view.
        const int open = tabs()->count();
        js(u"closeTab(currentId)"_s);
        QTRY_COMPARE(tabs()->count(), open - 1); // it waits for the page's last answers
        js(u"commands.reopenTab()"_s);
        QVERIFY(loaded(u"Three"_s));
        QVERIFY(js(u"currentTab.canGoBack && !currentTab.canGoForward"_s).toBool());
        js(u"commands.back()"_s);
        QVERIFY(loaded(u"Two"_s));
        js(u"commands.back()"_s);
        QVERIFY(loaded(u"News"_s));
        QVERIFY(!js(u"currentTab.canGoBack"_s).toBool());
        js(u"commands.forward()"_s);
        QVERIFY(loaded(u"Two"_s));
        QVERIFY(js(u"currentTab.canGoBack && currentTab.canGoForward"_s).toBool());
        go(u"cdn.test/tonews"_s); // somewhere new: no way forward any more
        QVERIFY(loaded(u"To news"_s));
        QVERIFY(!js(u"currentTab.canGoForward"_s).toBool());
        js(u"commands.back()"_s);
        QVERIFY(loaded(u"Two"_s));
    }

    void splitGroupsAndPalette()
    {
        const int left = js(u"openTab('%1')"_s.arg(server.url(u"cdn.test/two"_s))).toInt();
        QVERIFY(loaded(u"Two"_s));
        const int right = js(u"openTab('%1')"_s.arg(server.url(u"cdn.test/three"_s))).toInt();
        QVERIFY(loaded(u"Three"_s));
        js(u"splitWith(%1)"_s.arg(left));
        QTRY_VERIFY(js(u"views[%1].visible && views[%2].visible"_s.arg(left).arg(right)).toBool());
        QVERIFY(js(u"views[%1].x > views[%2].width - 20 && views[%1].width > 300"_s.arg(left).arg(right)).toBool());
        shot("split");
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"(p => Qt.point(p.x, p.y))(views[%1].mapToItem(null, 300, 400))"_s.arg(left)).toPoint());
        QTRY_COMPARE(js(u"currentId"_s).toInt(), left); // clicking a half makes it the current tab
        js(u"commands.split()"_s);
        QTRY_VERIFY(!js(u"views[%1].visible"_s.arg(right)).toBool());

        tabs()->setGroup(left, u"Work"_s);
        tabs()->setGroup(right, u"Work"_s);
        shot("group");
        tabs()->foldGroup(u"Work"_s, true);
        QVERIFY(js(u"isFolded('Work')"_s).toBool());
        for (const char *layout : {"top", "side"}) {
            app->part<Settings>()->set(u"tabLayout"_s, QString::fromLatin1(layout));
            shot(layout);
        }

        QTest::keyClick(win, Qt::Key_K, Qt::ControlModifier);
        QTest::qWait(150);
        type(u"encrypted dns"_s);
        QTest::qWait(100);
        shot("palette");
        QTest::keyClick(win, Qt::Key_Return);
        QTRY_COMPARE(js(u"currentTab.pageName + '/' + currentTab.pagePart"_s).toString(), u"settings/privacy"_s);
        QTest::qWait(500);
        shot("found");
    }

    void pinnedTilesAndPanels()
    {
        const int id = js(u"openTab('%1')"_s.arg(server.url(u"cdn.test/two"_s))).toInt();
        QVERIFY(loaded(u"Two"_s));
        QTRY_VERIFY(js(u"!!thumbs[%1]"_s.arg(id)).toBool()); // the picture for its preview
        tabs()->set(id, u"pinned"_s, true);
        js(u"openTab('%1')"_s.arg(server.url(u"cdn.test/three"_s)));
        QVERIFY(loaded(u"Three"_s));
        shot("pinned");
        js(u"readLater()"_s);
        QCOMPARE(app->part<Library>()->reading().size(), 1);
        for (const char *panel : {"bookmarks", "reading", "history", "downloads"}) {
            js(u"side.panel = '%1'"_s.arg(QString::fromLatin1(panel)));
            shot(QByteArray("panel-").append(panel).constData());
        }
        js(u"side.panel = 'tabs'; openPage('reading')"_s);
        shot("reading");
        app->part<Library>()->removeReading(app->part<Library>()->reading().first().toMap().value(u"url"_s).toString());
        js(u"closeTab(%1)"_s.arg(id));
        QTRY_VERIFY(js(u"!thumbs[%1]"_s.arg(id)).toBool()); // and goes with the tab
    }

    void omnibox()
    {
        app->part<Library>()->visit(QUrl(u"https://news.example/moonlight"_s), u"Moonlight"_s);
        js(u"commands.address()"_s);
        type(u"moonlight"_s);
        QTest::qWait(150);
        shot("omnibox");
        QTest::keyClick(win, Qt::Key_Escape);
        js(u"commands.address()"_s);
        type(u"clear"_s);
        QTest::keyClick(win, Qt::Key_Escape);
        js(u"commands.searchTabs()"_s);
        QTest::qWait(150);
        shot("search-tabs");
        QTest::keyClick(win, Qt::Key_Escape);
    }

    void picturesOfPages()
    {
        js(u"openTab('%1')"_s.arg(server.url(u"news.test/tall"_s)));
        QVERIFY(loaded(u"Tall"_s));
        const QDir out(app->part<Settings>()->text(u"downloadDir"_s));
        QDir().mkpath(out.path());
        js(u"commands.capturePage()"_s);
        const auto files = [&] { return QDir(out.path()).entryList({u"Tall*.png"_s}); };
        QTRY_COMPARE_WITH_TIMEOUT(files().size(), 1, 8000);
        const QImage all(out.filePath(files().first()));
        QVERIFY2(all.height() >= 2990, qPrintable(QString::number(all.height())));
        QCOMPARE(all.pixelColor(all.width() / 2, 2900), QColor(0, 0, 255)); // the far end is really there
        QTRY_VERIFY(js(u"Math.abs(currentTab.view.height - currentTab.height) < 1"_s).toBool());
        js(u"commands.captureArea()"_s);
        QTRY_VERIFY(js(u"capture.visible"_s).toBool());
        const QPoint at = js(u"(p => Qt.point(p.x, p.y))(capture.mapToItem(null, 100, 100))"_s).toPoint();
        QTest::mousePress(win, Qt::LeftButton, {}, at);
        QTest::mouseMove(win, at + QPoint(120, 60));
        QTest::mouseMove(win, at + QPoint(200, 90));
        QTest::mouseRelease(win, Qt::LeftButton, {}, at + QPoint(200, 90));
        shot("capture");
        QVERIFY(click(u"Save picture"_s));
        QTRY_COMPARE(files().size(), 2);
        bool found = false;
        for (const QString &f : files())
            found |= QImage(out.filePath(f)).size() == QSize(200, 90);
        QVERIFY(found);
    }

    void ownWindowFrame()
    {
        app->part<Settings>()->set(u"windowControls"_s, u"show"_s);
        QTRY_VERIFY(js(u"ownFrame"_s).toBool());
        QTRY_VERIFY(win->isExposed());
        shot("frame");
        app->part<Settings>()->set(u"tabLayout"_s, u"top"_s);
        shot("frame-top");
        app->part<Settings>()->reset(u"tabLayout"_s);
        app->part<Settings>()->set(u"windowControls"_s, u"hide"_s);
        QTRY_VERIFY(!js(u"ownFrame"_s).toBool());
        app->part<Settings>()->reset(u"windowControls"_s);
    }

    void readerView()
    {
        go(u"news.test/article"_s);
        QVERIFY(loaded(u"Article"_s));
        js(u"commands.reader()"_s);
        QTRY_VERIFY(js(u"currentTab.reading"_s).toBool());
        QCOMPARE(page(u"getComputedStyle(document.getElementById('aether-reader')).position"_s).toString(), u"fixed"_s);
        shot("reader");
        js(u"commands.reader()"_s);
        QTRY_VERIFY(!js(u"currentTab.reading"_s).toBool());
        QCOMPARE(page(u"document.getElementById('aether-reader')"_s), QVariant::fromValue(nullptr));
    }

    void savesAndFillsLogins()
    {
        auto *vault = app->part<Vault>();
        vault->keepInMemory(); // never the store of whoever runs the tests
        go(u"news.test/signin"_s);
        QVERIFY(loaded(u"Sign in"_s));
        QCOMPARE(page(u"typeof window.__aetherLogin"_s).toString(), u"undefined"_s); // pages cannot see it
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"(p => Qt.point(p.x, p.y))(currentTab.mapToItem(null, 50, 15))"_s).toPoint());
        type(u"ann"_s);
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"(p => Qt.point(p.x, p.y))(currentTab.mapToItem(null, 50, 75))"_s).toPoint());
        type(u"s3cret"_s);
        QTest::keyClick(win, Qt::Key_Return);
        QVERIFY(loaded(u"Three"_s));
        QTRY_COMPARE(js(u"currentTab.offered?.user ?? ''"_s).toString(), u"ann"_s);
        shot("savelogin");
        QVERIFY(click(u"Save"_s));
        go(u"news.test/signin"_s);
        QVERIFY(loaded(u"Sign in"_s));
        QTRY_COMPARE(js(u"currentTab.logins.length"_s).toInt(), 1);
        QCOMPARE(page(u"document.getElementById('p').value"_s).toString(), QString()); // not before the user asks
        js(u"currentTab.fillLogin('ann')"_s);
        QTRY_COMPARE(page(u"document.getElementById('u').value + '/' + document.getElementById('p').value"_s).toString(), u"ann/s3cret"_s);
        go(u"cdn.test/signin"_s); // another site gets nothing
        QVERIFY(loaded(u"Sign in"_s));
        QTest::qWait(200);
        QCOMPARE(js(u"currentTab.logins.length"_s).toInt(), 0);
        js(u"currentTab.fillLogin('ann')"_s);
        QTest::qWait(200);
        QCOMPARE(page(u"document.getElementById('p').value"_s).toString(), QString());
        app->openWindow(true, {}, server.url(u"news.test/signin"_s));
        QTRY_COMPARE(app->windows().size(), 2);
        app->windows().last()->close();
        QTRY_COMPARE(app->windows().size(), 1);
    }

    void fillsInDetails()
    {
        app->part<Vault>()->keepInMemory();
        app->part<Vault>()->saveDetails({{u"email"_s, u"ann@example.org"_s}, {u"firstName"_s, u"Ann"_s}, {u"city"_s, u"Bonn"_s}, {u"country"_s, u"Germany"_s}, {u"phone"_s, u"123"_s}, {u"street"_s, u"Way 1"_s}}, {});
        go(u"news.test/form"_s);
        QVERIFY(loaded(u"Form"_s));
        const QString values = u"['m','f','c','l','h','o','x'].map(i => document.getElementById(i).value).join('|')"_s;
        QCOMPARE(page(values).toString(), u"||||||"_s);
        page(u"document.getElementById('m').focus()"_s);
        js(u"currentTab.fillDetails()"_s);
        // The hidden ones stay empty: they would give away more than one sees.
        QTRY_COMPARE(page(values).toString(), u"ann@example.org|Ann|Bonn|DE|||"_s);
        // A page may ask to be printed; it gets a question, not a file.
        QTest::keyClick(win, Qt::Key_F9);
        js(u"currentTab.view.runJavaScript('print()')"_s);
        QVERIFY(find(u"Save as PDF"_s) || QTest::qWaitFor([&] { return find(u"Save as PDF"_s) != nullptr; }, 3000));
    }

    void assistantAnswers()
    {
        auto *s = app->part<Settings>();
        auto *a = app->part<Assistant>();
        app->part<Vault>()->keepInMemory();
        QVERIFY(!a->ready());
        QVERIFY(!Assistant::addressProblem(u"http://example.org/v1"_s).isEmpty()); // no key over an open line
        s->set(u"assistantProvider"_s, u"openai"_s);
        s->set(u"assistantUrl"_s, u"http://127.0.0.1:%1/v1"_s.arg(server.serverPort()));
        s->set(u"assistantModel"_s, u"tiny"_s);
        QTRY_VERIFY(a->ready());
        go(u"news.test/article"_s);
        QVERIFY(loaded(u"Article"_s));
        js(u"commands.assistant()"_s);
        a->ask(u"Hello"_s);
        QTRY_VERIFY(!a->busy());
        QCOMPARE(a->error(), QString());
        QCOMPARE(a->messages().last().toMap()[u"text"_s].toString(), u"Good day"_s);
        QVERIFY(!server.requests[u"127.0.0.1/v1/chat/completions"_s].contains("Paragraph")); // the page was not asked about
        QVERIFY(click(u"Summarise"_s));
        QTRY_VERIFY(a->messages().size() == 4 && !a->busy());
        QVERIFY(server.requests[u"127.0.0.1/v1/chat/completions"_s].contains("Paragraph"));
        shot("assistant");

        a->clear();
        a->setClaudeAddress(QUrl(u"http://127.0.0.1:%1/claude"_s.arg(server.serverPort())));
        s->set(u"assistantProvider"_s, u"anthropic"_s);
        s->set(u"assistantModel"_s, QString());
        QTRY_VERIFY(a->ready());
        a->ask(u"Hello"_s);
        QTRY_VERIFY(!a->busy());
        QVERIFY(!a->error().isEmpty()); // no key yet
        app->part<Vault>()->saveKey(u"anthropic"_s, u"k-1"_s, {});
        QTest::qWait(100);
        a->ask(u"Hello"_s);
        QTRY_VERIFY(!a->busy());
        QCOMPARE(a->messages().last().toMap()[u"text"_s].toString(), u"Bonjour"_s);
        const QByteArray sent = server.requests[u"127.0.0.1/claude"_s];
        QVERIFY(sent.toLower().contains("x-api-key: k-1"));
        QVERIFY(sent.contains(R"("model":"claude-opus-5-6")"));
        a->clear();
        js(u"commands.assistant()"_s);
        s->set(u"assistantProvider"_s, QString());
    }

    // The engine crashes on an answer for a view that is being taken down.
    void survivesLateAnswers()
    {
        const QString ask = u"for (let i = 0; i < 20; ++i) currentTab.evaluate('let s=0;for(let i=0;i<2e6;++i)s+=i;s', () => {})"_s;
        for (int i = 0; i < 6; ++i) {
            const int open = tabs()->count();
            js(u"openTab('%1')"_s.arg(server.url(u"cdn.test/two"_s)));
            QVERIFY(loaded(u"Two"_s));
            js(ask);
            if (i % 2)
                js(u"currentTab.navigate('aether://history')"_s);
            js(u"closeTab(currentId)"_s);
            QTRY_COMPARE(tabs()->count(), open);
        }
        for (int i = 0; i < 4; ++i) {
            app->openWindow(false, {}, server.url(u"cdn.test/two"_s));
            QTRY_COMPARE(app->windows().size(), 2);
            QWindow *other = app->windows().last();
            QTest::qWait(500);
            QQmlExpression e(qmlContext(other), other, ask);
            e.evaluate();
            other->close();
            QTRY_COMPARE(app->windows().size(), 1);
            QTest::qWait(300);
        }
        win->requestActivate();
    }

    // A signed package around a content script that marks every page.
    void addsAnExtension()
    {
        QTemporaryDir dir;
        QFile f(dir.filePath(u"sample.crx"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray::fromBase64("Q3IyNAMAAAAEAAAAaGVhZFBLAwQUAAAAAAAAACFcltlBNnsAAAB7AAAADQAAAG1hbmlmZXN0Lmpzb257Im1hbmlmZXN0X3ZlcnNpb24iOiAzLCAibmFtZSI6ICJTYW1wbGUiLCAidmVyc2lvbiI6ICIxIiwgImNvbnRlbnRfc2NyaXB0cyI6IFt7Im1hdGNoZXMiOiBbIjxhbGxfdXJscz4iXSwgImpzIjogWyJhLmpzIl19XX1QSwMEFAAAAAAAAAAhXH0i9UstAAAALQAAAAQAAABhLmpzZG9jdW1lbnQuZG9jdW1lbnRFbGVtZW50LmRhdGFzZXQuc2FtcGxlPSJ5ZXMiUEsBAhQDFAAAAAAAAAAhXJbZQTZ7AAAAewAAAA0AAAAAAAAAAAAAAKQBAAAAAG1hbmlmZXN0Lmpzb25QSwECFAMUAAAAAAAAACFcfSL1Sy0AAAAtAAAABAAAAAAAAAAAAAAApAGmAAAAYS5qc1BLBQYAAAAAAgACAG0AAAD1AAAAAAA="));
        f.close();
        QVERIFY(app->extensionSource(QUrl(u"file:///etc/hostname"_s)).isEmpty());
        const QString source = app->extensionSource(QUrl::fromLocalFile(f.fileName()));
        QVERIFY(!source.isEmpty());
        go(u"cdn.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        const QString manager = u"currentTab.view.profile.extensionManager"_s;
        js(manager + u".installExtension('%1')"_s.arg(source));
        const QString mine = manager + u".extensions.find(e => e.name === 'Sample')"_s;
        QTRY_VERIFY(js(u"!!"_s + mine).toBool());
        js(manager + u".setExtensionEnabled(%1, true)"_s.arg(mine));
        QTRY_VERIFY(js(mine + u".isEnabled"_s).toBool());
        go(u"cdn.test/three"_s);
        QVERIFY(loaded(u"Three"_s));
        QTRY_COMPARE(page(u"document.documentElement.dataset.sample"_s).toString(), u"yes"_s);
        js(manager + u".uninstallExtension(%1)"_s.arg(mine));
        QTRY_VERIFY(!js(u"!!"_s + mine).toBool());
    }

    void savedSessions()
    {
        js(u"openTab('%1')"_s.arg(server.url(u"cdn.test/two"_s)));
        QVERIFY(loaded(u"Two"_s));
        const int count = tabs()->count();
        app->saveSessionAs(u"Trip"_s);
        QCOMPARE(app->savedSessions().first().toMap()[u"tabs"_s].toInt(), count);
        QVERIFY(app->openSavedSession(u"Trip"_s));
        QCOMPARE(app->windows().size(), 2);
        QCOMPARE(tabs(app->windows().last())->count(), count);
        app->windows().last()->close();
        QTRY_COMPARE(app->windows().size(), 1);
        app->deleteSavedSession(u"Trip"_s);
        QVERIFY(app->savedSessions().isEmpty());
        win->requestActivate();
    }

    void dnsStepsBack()
    {
        auto *s = app->part<Settings>();
        auto *dns = app->part<DnsGuard>();
        QVERIFY(!dns->encrypted());
        s->set(u"dnsProvider"_s, u"custom"_s);
        s->set(u"dnsCustom"_s, u"https://127.0.0.1:1/dns-query"_s); // nobody answers
        s->set(u"dnsMode"_s, u"strict"_s);
        QVERIFY(dns->encrypted());
        QVERIFY(!dns->tryWithoutEncryption(u"a.test"_s));
        s->set(u"dnsMode"_s, u"secure"_s);
        QTRY_VERIFY(!dns->encrypted());
        s->set(u"dnsMode"_s, u"system"_s);
    }

    void sitePanelControlsScripts()
    {
        QVERIFY(click(u"Encrypted connection. Site settings"_s) || click(u"Not encrypted. Site settings"_s));
        QTRY_VERIFY(js(u"sitePanel.opened"_s).toBool());
        shot("sitepanel");
        auto *rules = app->part<SiteRules>();
        rules->set(u"news.test"_s, u"cdn.test"_s, u"script"_s, u"block"_s, true);
        js(u"sitePanel.reload()"_s);
        QTest::qWait(100);
        QVERIFY(loaded(u"News"_s));
        QCOMPARE(page(u"[window.own,window.lib]"_s).toList(), (QVariantList{1, QVariant::fromValue(nullptr)}));
        // JavaScript as a whole: inline script stops as well.
        rules->set(u"news.test"_s, u"*"_s, u"javascript"_s, u"block"_s, true);
        const qsizetype before = server.seen.count(u"news.test/own.js"_s);
        js(u"reload(false)"_s);
        QTest::qWait(700);
        QVERIFY(loaded(u"News"_s));
        QCOMPARE(server.seen.count(u"news.test/own.js"_s), before);
        rules->resetSite(u"news.test"_s);
        // One click relaxation
        QTest::mouseClick(win, Qt::LeftButton, {}, {5, 500});
        js(u"sitePanel.open()"_s);
        QVERIFY(click(u"Fix site"_s));
        QTRY_VERIFY(server.seen.contains(u"ads.test/ad.js"_s));
        QCOMPARE(app->part<Shield>()->levelFor(js(u"currentTab.url"_s).toUrl()), u"off"_s);
        rules->resetSite(u"news.test"_s);
    }

    void thirdPartyCookies()
    {
        js(u"reload(false)"_s);
        QTest::qWait(500);
        QVERIFY(loaded(u"News"_s));
        js(u"reload(false)"_s);
        QTest::qWait(500);
        QVERIFY(!server.requests[u"frame.test/cookie"_s].contains("seen=1"));
        go(u"frame.test/cookie"_s);
        QVERIFY(loaded(u"Cookie"_s));
        js(u"reload(false)"_s);
        QTRY_VERIFY(server.requests[u"frame.test/cookie"_s].contains("seen=1"));
    }

    void clicksBackAndShortcuts()
    {
        go(u"news.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        const QPoint inPage = js(u"pageArea.mapToItem(null, 50, 30)"_s).toPointF().toPoint();
        QTest::qWait(300);
        QTest::mouseClick(win, Qt::LeftButton, {}, inPage);
        QVERIFY(loaded(u"Three"_s));
        QVERIFY(click(u"Back"_s));
        QVERIFY(loaded(u"Two"_s));
        QTest::keyClick(win, Qt::Key_Right, Qt::AltModifier);
        QVERIFY(loaded(u"Three"_s));
        // Middle click opens a background tab that loads by itself.
        QVERIFY(click(u"Back"_s));
        QVERIFY(loaded(u"Two"_s));
        QTest::qWait(300);
        const int count = tabs()->count();
        QTest::mouseClick(win, Qt::MiddleButton, {}, inPage);
        QTRY_COMPARE(tabs()->count(), count + 1);
        const int fresh = tabs()->idsIn(tabs()->workspace()).last();
        QTRY_COMPARE(tabs()->get(fresh, u"title"_s).toString(), u"Three"_s);
        QVERIFY(tabs()->current() != fresh);
        QTest::keyClick(win, Qt::Key_Tab, Qt::ControlModifier);
        QCOMPARE(tabs()->current(), fresh);
        QTest::keyClick(win, Qt::Key_W, Qt::ControlModifier);
        QTRY_COMPARE(tabs()->count(), count);
        QTest::keyClick(win, Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(tabs()->count(), count + 1);
        QVERIFY(loaded(u"Three"_s));
        QTest::keyClick(win, Qt::Key_W, Qt::ControlModifier);
        QTRY_COMPARE(tabs()->count(), count);
    }

    void findInPageAndZoom()
    {
        go(u"news.test/"_s);
        QVERIFY(loaded(u"News"_s));
        QTest::keyClick(win, Qt::Key_F, Qt::ControlModifier);
        type(u"findme"_s);
        QTRY_COMPARE(js(u"find.matches"_s).toInt(), 2);
        shot("find");
        QTest::keyClick(win, Qt::Key_Escape);
        QVERIFY(!js(u"find.visible"_s).toBool());
        QTest::keyClick(win, Qt::Key_Equal, Qt::ControlModifier);
        QCOMPARE(js(u"currentTab.view.zoomFactor"_s).toDouble(), 1.1);
        go(u"other.test/three"_s);
        QVERIFY(loaded(u"Three"_s));
        QTRY_COMPARE(js(u"currentTab.view.zoomFactor"_s).toDouble(), 1.0);
        go(u"news.test/"_s);
        QVERIFY(loaded(u"News"_s));
        QTRY_COMPARE(js(u"currentTab.view.zoomFactor"_s).toDouble(), 1.1);
        QTest::keyClick(win, Qt::Key_0, Qt::ControlModifier);
    }

    void popupsAndRedirects()
    {
        go(u"news.test/popup"_s);
        QVERIFY(loaded(u"Popup"_s));
        const int count = tabs()->count();
        QTRY_COMPARE(js(u"currentTab.blockedPopups.length"_s).toInt(), 1);
        QCOMPARE(tabs()->count(), count);
        QTest::qWait(300);
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"pageArea.mapToItem(null, 20, 40)"_s).toPointF().toPoint());
        QTRY_COMPARE(tabs()->count(), count + 1); // the user's own click is fine
        QVERIFY(loaded(u"Two"_s));
        js(u"closeTab(currentId)"_s);
        QTRY_COMPARE(tabs()->count(), count);
        go(u"news.test/redirect"_s);
        QVERIFY(loaded(u"Redirect"_s));
        QTest::qWait(500);
        QVERIFY(loaded(u"Redirect"_s));
        QVERIFY(!server.seen.contains(u"bait.test/three"_s));
        QVERIFY(click(u"Open anyway"_s));
        QVERIFY(loaded(u"Three"_s));
    }

    void permissionsAsk()
    {
        // Geolocation needs a secure origin; localhost counts as one.
        go(u"localhost/ask"_s);
        QTRY_COMPARE_WITH_TIMEOUT(js(u"currentTab.asks.length"_s).toInt(), 1, 8000);
        shot("permission");
        QVERIFY(click(u"Block"_s));
        QVERIFY(loaded(u"no1"_s));
        js(u"reload(false)"_s);
        QTest::qWait(600);
        QVERIFY(loaded(u"no1"_s)); // remembered, not asked again
        QCOMPARE(js(u"currentTab.asks.length"_s).toInt(), 0);
    }

    void dialogs()
    {
        go(u"news.test/alert"_s);
        QTRY_VERIFY_WITH_TIMEOUT(js(u"scriptDialog.opened"_s).toBool(), 8000);
        js(u"promptField.text = 'typed'"_s);
        shot("prompt");
        QVERIFY(click(u"OK"_s));
        QVERIFY(loaded(u"typed"_s));
        go(u"news.test/login"_s);
        QTRY_VERIFY_WITH_TIMEOUT(js(u"login.opened"_s).toBool(), 8000);
        js(u"user.text = 'me'; password.text = 'pw'"_s);
        server.pages[u"/login"_s] = {"<title>In</title>"};
        QVERIFY(click(u"Sign in"_s));
        QVERIFY(loaded(u"In"_s));
        QVERIFY(server.requests[u"news.test/login"_s].contains("Basic " + QByteArray("me:pw").toBase64()));
        QCOMPARE(js(u"password.text"_s).toString(), QString());
    }

    void unsafeDownloads()
    {
        auto *d = app->part<Downloads>();
        const QString dir = app->part<Settings>()->text(u"downloadDir"_s);
        go(u"news.test/setup.sh"_s);
        QTRY_COMPARE_WITH_TIMEOUT(d->index(0).data(Downloads::StateRole).toString(), u"unconfirmed"_s, 8000);
        QVERIFY(!QFile::exists(dir + u"/setup.sh"));
        QVERIFY(QFile::exists(dir + u"/setup.sh.unconfirmed"));
        js(u"openPage('downloads')"_s);
        shot("downloads");
        QVERIFY(click(u"Keep"_s));
        QVERIFY(QFile::exists(dir + u"/setup.sh"));
        QVERIFY(!QFileInfo(dir + u"/setup.sh"_s).isExecutable());
        closeCurrent();
    }

    void failuresAreExplained()
    {
        go(u"news.test/missing"_s);
        QVERIFY(loaded(u"Lost"_s)); // the site's own error page stays
        QVERIFY(js(u"currentTab.problem === null"_s).toBool());
        js(u"go('http://nowhere.test/')"_s); // port 80 is upgraded to HTTPS, which fails
        QTRY_COMPARE_WITH_TIMEOUT(js(u"currentTab.problem?.kind ?? ''"_s).toString(), u"https"_s, 10000);
        shot("https-only");
        go(u"news.test/three"_s);
        QVERIFY(loaded(u"Three"_s));
        QCOMPARE(js(u"currentTab.problem === null"_s).toBool(), true);
        QTest::qWait(200);
        kill(js(u"currentTab.view.renderProcessPid"_s).toInt(), SIGKILL);
        QTRY_COMPARE(js(u"currentTab.problem?.kind ?? ''"_s).toString(), u"crash"_s);
        QVERIFY(click(u"Try again"_s));
        QVERIFY(loaded(u"Three"_s));
        QVERIFY(js(u"currentTab.problem === null"_s).toBool());
    }

    void sleepingTabs()
    {
        go(u"news.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        const int id = tabs()->current();
        js(u"openTab('%1')"_s.arg(server.url(u"news.test/three"_s)));
        QVERIFY(loaded(u"Three"_s));
        js(u"sleepTab(%1)"_s.arg(id));
        QTRY_COMPARE(tabs()->get(id, u"state"_s).toString(), u"discarded"_s);
        tabs()->setCurrent(id);
        QVERIFY(loaded(u"Two"_s));
        QTRY_COMPARE(tabs()->get(id, u"state"_s).toString(), u"active"_s);
        QVERIFY(js(u"currentTab.canGoBack"_s).toBool()); // history survives

        // Typed text keeps a tab awake.
        go(u"news.test/"_s);
        QVERIFY(loaded(u"News"_s));
        QTest::qWait(300);
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"pageArea.mapToItem(null, 60, 230)"_s).toPointF().toPoint());
        QTest::qWait(150);
        type(u"draft"_s);
        QTRY_COMPARE(page(u"document.getElementById('t').value"_s).toString(), u"draft"_s);
        tabs()->step(1);
        QVERIFY(tabs()->current() != id);
        js(u"sleepTab(%1)"_s.arg(id));
        QTRY_COMPARE(js(u"views[%1].awakeReason"_s.arg(id)).toString(), u"unsaved input"_s);
        QCOMPARE(tabs()->get(id, u"state"_s).toString(), u"active"_s);
        closeCurrent();
    }

    void privateWindowsLeaveNothing()
    {
        auto *library = app->part<Library>();
        app->handle({{server.url(u"secret.test/cookie"_s)}, {}, {}, false, true});
        QCOMPARE(app->windows().size(), 2);
        QQuickWindow *normal = win;
        win = app->windows().last();
        QVERIFY(js(u"isPrivate"_s).toBool());
        QVERIFY(loaded(u"Cookie"_s));
        // The normal profile's cookie for the same site is not visible here.
        go(u"frame.test/cookie"_s);
        QTest::qWait(500);
        QVERIFY(!server.requests[u"frame.test/cookie"_s].contains("seen=1"));
        js(u"reload(false)"_s);
        QTRY_VERIFY(server.requests[u"frame.test/cookie"_s].contains("seen=1"));
        shot("private");
        QVERIFY(library->history(u"secret"_s, 5).isEmpty());
        win->close();
        win = normal;
        QTRY_COMPARE(app->windows().size(), 1);
        QTest::qWait(900);
        // A new private window starts empty again.
        app->handle({{server.url(u"frame.test/cookie"_s)}, {}, {}, false, true});
        win = app->windows().last();
        QVERIFY(loaded(u"Cookie"_s));
        QVERIFY(!server.requests[u"frame.test/cookie"_s].contains("seen=1"));
        win->close();
        win = normal;
        QTest::qWait(700);
    }

    void workspacesSeparateTabs()
    {
        const int here = tabs()->countIn(u"personal"_s);
        QVERIFY(here > 0);
        js(u"goToSpace('development')"_s);
        QCOMPARE(js(u"currentTab.pageName"_s).toString(), u"newtab"_s);
        go(u"news.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        shot("workspace");
        QTest::keyClick(win, Qt::Key_D, Qt::ControlModifier);
        QCOMPARE(app->part<Library>()->bookmarks(u"development"_s).size(), 1);
        QVERIFY(app->part<Library>()->bookmarks(u"personal"_s).isEmpty());
        js(u"goToSpace('temporary')"_s);
        QCOMPARE(js(u"currentTab.profile"_s).toString(), u"@temporary"_s);
        js(u"goToSpace('personal')"_s);
        QCOMPARE(tabs()->countIn(u"personal"_s), here);
    }

    void everyPageOpens()
    {
        app->part<Vault>()->keepInMemory();
        for (const char *p : {"history", "bookmarks", "reading", "downloads", "shield", "shield/sites", "shield/lists", "shield/rules", "shield/log",
                              "performance", "settings/appearance", "settings/general", "settings/search", "settings/privacy",
                              "settings/shield", "settings/scripts", "settings/performance", "settings/downloads",
                              "settings/workspaces", "settings/passwords", "settings/sessions", "settings/assistant", "settings/extensions", "settings/shortcuts", "settings/advanced", "settings/about"}) {
            js(u"openPage('%1')"_s.arg(QString::fromLatin1(p)));
            QTest::qWait(QByteArray(p) == "performance" ? 4500 : 80);
            QVERIFY2(js(u"currentTab.internal"_s).toBool(), p);
            shot(QByteArray(p).replace('/', '-').constData());
        }
        app->part<Settings>()->set(u"assistantProvider"_s, u"anthropic"_s);
        shot("settings-assistant-on");
        app->part<Settings>()->reset(u"assistantProvider"_s);
        // Light theme and icon-only sidebar
        app->part<Settings>()->set(u"theme"_s, u"light"_s);
        app->part<Settings>()->set(u"sidebarCollapsed"_s, true);
        js(u"openPage('shield')"_s);
        shot("light");
        app->part<Settings>()->reset(u"sidebarCollapsed"_s);
        app->part<Settings>()->set(u"highContrast"_s, true);
        app->part<Settings>()->set(u"textScale"_s, 1.25);
        js(u"openPage('settings/appearance')"_s);
        shot("light-contrast-large");
        app->part<Settings>()->reset(u"theme"_s);
        shot("dark-contrast-large");
        app->part<Settings>()->reset(u"highContrast"_s);
        app->part<Settings>()->reset(u"textScale"_s);
    }

    void recordsAShortcut()
    {
        js(u"openPage('settings/shortcuts')"_s);
        QTest::qWait(200);
        QCOMPARE(js(u"recordingKeys"_s).toBool(), false);
        QVERIFY(app->part<Shortcuts>()->assign(u"history"_s, u"Ctrl+Alt+H"_s).isEmpty());
        QTest::keyClick(win, Qt::Key_H, Qt::ControlModifier | Qt::AltModifier);
        QTRY_COMPARE(js(u"currentTab.pageName"_s).toString(), u"history"_s);
        app->part<Shortcuts>()->resetAll();
    }

    void lastTabAndNoWarnings()
    {
        js(u"tabs.closeOthers(currentId); closeTab(currentId)"_s);
        QTRY_COMPARE(js(u"currentTab?.pageName ?? ''"_s).toString(), u"newtab"_s);
        // QML mistakes show up as warnings; there must be none.
        QStringList ours;
        for (const QString &w : std::as_const(warnings))
            if (w.contains(u"qrc:") || w.contains(u"expression failed") || w.startsWith(u"aether"))
                ours.append(w);
        ours.removeDuplicates();
        QVERIFY2(ours.isEmpty(), qPrintable(ours.join(u'\n')));
    }

    void cleanupTestCase() { app.reset(); }
};

int main(int argc, char **argv)
{
    QTemporaryDir home;
    for (const char *v : {"XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_CONFIG_HOME"}) {
        const QByteArray dir = home.path().toLocal8Bit() + '/' + v;
        QDir().mkpath(QString::fromLocal8Bit(dir));
        qputenv(v, dir);
    }
    if (!qEnvironmentVariableIsSet("AETHER_TEST_ON_SCREEN"))
        qputenv("QT_QPA_PLATFORM", "offscreen"); // never on the desktop by accident
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", "--host-resolver-rules=\"MAP *.test 127.0.0.1\"");
    QCoreApplication::setApplicationName(u"aether"_s);
    QtWebEngineQuick::initialize();
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle(u"Basic"_s);
    TestApp t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_app.moc"
