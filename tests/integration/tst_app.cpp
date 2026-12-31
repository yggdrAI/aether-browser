// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Runs the real browser against a local web server and works it with real
// mouse and key events. Set AETHER_SHOTS to a directory to keep screenshots.
#include "App.h"
#include "TestPages.h"
#include "WebServer.h"
#include "browser/Profiles.h"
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

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QImage>
#include <QJsonDocument>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQmlPropertyMap>
#include <QQuickItem>
#include <QQuickStyle>
#include <QSGRendererInterface>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QNetworkCookie>
#include <QTemporaryDir>
#include <QSignalSpy>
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
    // Text that sticks out of the page, or has no room left to be read.
    QStringList misfits(QQuickItem *in, QQuickItem *frame)
    {
        QStringList out;
        for (QQuickItem *c : in->childItems()) {
            if (!c->isVisible() || c->opacity() == 0)
                continue;
            const QString text = c->property("text").toString();
            if (c->inherits("QQuickText") && !text.isEmpty()) {
                const QRectF r = c->mapRectToItem(frame, QRectF(0, 0, qMin(c->width(), c->implicitWidth()), 1));
                if (r.right() > frame->width() + 1 || r.left() < -1)
                    out.append(u"outside: "_s + text.left(40));
                else if (r.width() < qMin(24.0, c->implicitWidth() - 1))
                    out.append(u"squeezed: "_s + text.left(40));
            }
            out += misfits(c, frame);
        }
        return out;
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
            for (const char *p : {"text", "tip", "objectName"})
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

    // Something on every page: blocked requests, rules, history, bookmarks, a reading list.
    void fillPages()
    {
        auto *shield = app->part<Shield>();
        for (int i = 0; i < 90; ++i) {
            const QUrl from(u"https://site-%1.test/"_s.arg(i % 7));
            shield->shouldBlock({.url = QUrl((i % 3 ? u"https://ads.test/banner-%1.js"_s : u"https://tracker.test/pixel-%1.gif"_s).arg(i)), .page = from, .category = i % 3 ? u"script"_s : u"image"_s, .type = i % 3 ? "script" : "image"});
            shield->countNavigation(QUrl(u"https://a-rather-long-host-name-%1.popads.test/"_s.arg(i % 11)), from, i % 3, false);
        }
        auto *rules = app->part<SiteRules>();
        rules->set(u"news.test"_s, u"a-rather-long-host-name.cdn.test"_s, u"script"_s, u"allow"_s, true);
        rules->set(u"*"_s, u"@3p"_s, u"*"_s, u"block"_s, false);
        rules->set(u"shop.test"_s, u"*"_s, u"javascript"_s, u"block"_s, false);
        auto *library = app->part<Library>();
        for (int i = 0; i < 60; ++i) {
            const QUrl u(u"https://site-%1.test/a/%2"_s.arg(i % 9).arg(i));
            library->visit(u, u"Article number %1 with a title of quite some length to be cut"_s.arg(i));
            if (i < 12) {
                library->addBookmark(u, u"Bookmark %1"_s.arg(i), tabs()->workspace());
                library->addReading(u, u"To read %1"_s.arg(i));
            }
        }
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
        if (qEnvironmentVariableIsSet("AETHER_TEST_ON_SCREEN"))
            return; // a desktop decides that itself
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
        // Google's sign-in refuses browsers without these.
        QCOMPARE(page(u"[typeof chrome.app,typeof chrome.loadTimes().requestTime,typeof chrome.csi().pageT].join()"_s).toString(), u"object,number,number"_s);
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
        app->part<Settings>()->set(u"tabLayout"_s, u"side"_s);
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
        app->part<Settings>()->reset(u"tabLayout"_s);
    }

    void addressButtons_data()
    {
        QTest::addColumn<QString>("layout");
        QTest::newRow("top") << u"top"_s;
        QTest::newRow("side") << u"side"_s;
    }

    void addressButtons()
    {
        QFETCH(QString, layout);
        auto *settings = app->part<Settings>();
        settings->set(u"tabLayout"_s, layout);
        settings->set(u"animations"_s, true);
        auto *library = app->part<Library>();
        auto press = [&](QQuickItem *item) {
            if (!item || !item->isVisible() || !item->isEnabled())
                return false;
            const QPoint point = item->mapToScene({item->width() / 2, item->height() / 2}).toPoint();
            QTest::mouseMove(win, point);
            QTest::mouseClick(win, Qt::LeftButton, {}, point);
            return true;
        };
        js(u"focusPage()"_s);
        go(u"news.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        QTest::qWait(350);
        QVERIFY(press(js(u"addressBar"_s).value<QQuickItem *>()));
        QTRY_VERIFY(js(u"addressBar.editing"_s).toBool());
        type(u"news.test:%1/article"_s.arg(server.serverPort()));
        QTest::keyClick(win, Qt::Key_Return);
        QVERIFY(loaded(u"Article"_s));
        QVERIFY(click(u"Back"_s));
        QVERIFY(loaded(u"Two"_s));
        QVERIFY(click(u"Forward"_s));
        QVERIFY(loaded(u"Article"_s));
        const auto requests = server.seen.count(u"news.test/article"_s);
        QVERIFY(click(u"Reload"_s));
        QTRY_VERIFY(server.seen.count(u"news.test/article"_s) > requests);
        QVERIFY(loaded(u"Article"_s));
        auto *bookmark = layout == u"top" ? js(u"star"_s).value<QQuickItem *>()
                                          : win->findChild<QQuickItem *>(u"addressBookmark"_s);
        QVERIFY(press(bookmark));
        QTRY_VERIFY(js(u"star.saved"_s).toBool());
        QVERIFY(press(bookmark));
        QTRY_VERIFY(!js(u"star.saved"_s).toBool());
        QVERIFY(click(u"Not encrypted. Site settings"_s));
        QTRY_VERIFY(js(u"sitePanel?.opened"_s).toBool());
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_VERIFY(!js(u"sitePanel.visible"_s).toBool());
        QVERIFY(click(u"addressShield"_s));
        QTRY_VERIFY(js(u"sitePanel.opened"_s).toBool());
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_VERIFY(!js(u"sitePanel.visible"_s).toBool());
        const auto action = [&](const QString &name) {
            return press(js(u"right.children.find(c => c.modelData === '%1')"_s.arg(name)).value<QQuickItem *>());
        };
        QVERIFY(action(u"readLater"_s));
        QTRY_COMPARE(library->reading().size(), 1);
        QVERIFY(action(u"readLater"_s));
        QTRY_COMPARE(library->reading().size(), 0);
        QVERIFY(action(u"reader"_s));
        QTRY_VERIFY(js(u"currentTab.reading"_s).toBool());
        QVERIFY(action(u"reader"_s));
        QTRY_VERIFY(!js(u"currentTab.reading"_s).toBool());
        QVERIFY(action(u"split"_s));
        QTRY_VERIFY(js(u"split.includes(currentId)"_s).toBool());
        QVERIFY(action(u"split"_s));
        QTRY_VERIFY(js(u"split.length === 0"_s).toBool());
        QVERIFY(click(u"Menu"_s));
        QTRY_VERIFY(js(u"menu.opened"_s).toBool());
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_VERIFY(!js(u"menu.visible"_s).toBool());
        if (layout == u"top") {
            QVERIFY(click(u"Hide the sidebar"_s));
            QTRY_VERIFY(settings->flag(u"sidebarCollapsed"_s));
            QVERIFY(click(u"Show the sidebar"_s));
            QTRY_VERIFY(!settings->flag(u"sidebarCollapsed"_s));
        }
        QVERIFY(click(u"Settings"_s));
        QTRY_COMPARE(js(u"currentTab.pageName"_s).toString(), u"settings"_s);
        QVERIFY(click(u"Search or enter an address"_s));
        QTRY_VERIFY(js(u"addressBar.editing"_s).toBool());
        QTest::keyClick(win, Qt::Key_Escape);
        QVERIFY(action(u"readLater"_s));
        QTRY_COMPARE(js(u"currentTab.pageName"_s).toString(), u"reading"_s);

        // A custom engine at the end of the list must still be clickable.
        settings->set(u"customEngines"_s, QVariantList{QVariantMap{
            {u"id"_s, u"local"_s}, {u"name"_s, u"Local search"_s},
            {u"keyword"_s, u"local"_s}, {u"url"_s, server.url(u"news.test/three?q=%s"_s)}}});
        QVERIFY(click(u"Search or enter an address"_s));
        type(u"blue sky"_s);
        QTest::qWait(350);
        QVERIFY(click(u"searchEngine-local"_s));
        QVERIFY(loaded(u"Three"_s));
        QVERIFY(server.requests[u"news.test/three"_s].startsWith("GET /three?q=blue%20sky "));
        settings->reset(u"customEngines"_s);

        QTcpServer waiting; // accept a connection but never complete the load
        QVERIFY(waiting.listen(QHostAddress::LocalHost));
        js(u"go('http://127.0.0.1:%1/')"_s.arg(waiting.serverPort()));
        QTRY_VERIFY(waiting.hasPendingConnections());
        QVERIFY(click(u"Stop"_s));
        QTRY_VERIFY(!js(u"currentTab.loading"_s).toBool());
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
        app->part<Settings>()->set(u"tabLayout"_s, u"side"_s);
        shot("frame-side");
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
        QVERIFY(click(u"Fill in a saved login"_s));
        QTRY_VERIFY(js(u"menu.opened"_s).toBool());
        QTest::keyClick(win, Qt::Key_Down);
        QTest::keyClick(win, Qt::Key_Return);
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
        // The first step lets go of what breaks pages, the second of everything.
        QCOMPARE(app->part<Shield>()->levelFor(js(u"currentTab.url"_s).toUrl()), u"gentle"_s);
        QVERIFY(loaded(u"News"_s));
        js(u"sitePanel.open()"_s);
        QVERIFY(click(u"Fix site"_s));
        QTRY_COMPARE(app->part<Shield>()->levelFor(js(u"currentTab.url"_s).toUrl()), u"off"_s);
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
                              "performance", "settings/appearance", "settings/layout", "settings/newtab", "settings/general", "settings/search", "settings/privacy",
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
    }

    void everyLook()
    {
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

    // Tabs on top, bookmarks bar and the bar of icons with its panels.
    void frontLayout()
    {
        auto *s = app->part<Settings>();
        fillPages();
        QVERIFY(js(u"onTop && side.width === side.slim"_s).toBool());
        js(u"openPage('newtab')"_s);
        QTRY_VERIFY(find(u"Bookmark 11"_s));
        go(u"cdn.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        QVERIFY(!js(u"marks.visible"_s).toBool()); // only on new tabs
        s->set(u"bookmarksBar"_s, u"always"_s);
        QTRY_VERIFY(js(u"marks.visible"_s).toBool());
        const int before = app->part<Library>()->bookmarks(tabs()->workspace(), {}).size();
        QVERIFY(js(u"star.visible && !star.saved"_s).toBool());
        js(u"star.clicked()"_s);
        QTRY_VERIFY(js(u"star.saved"_s).toBool());
        QTRY_COMPARE(app->part<Library>()->bookmarks(tabs()->workspace(), {}).size(), before + 1);
        const double narrow = js(u"pageArea.width"_s).toDouble();
        QVERIFY(click(u"History"_s));
        QTRY_VERIFY(js(u"side.open && pageArea.width < %1 - 200"_s.arg(narrow)).toBool());
        shot("front-panel");
        s->set(u"sidebarSide"_s, u"right"_s);
        QTRY_VERIFY(js(u"sideBox.x > pageArea.x + pageArea.width - 1 && pageArea.x === 8"_s).toBool());
        shot("front-right");
        QVERIFY(click(u"Close the panel"_s));
        QTRY_COMPARE(js(u"pageArea.width"_s).toDouble(), narrow);
        js(u"commands.toggleSidebar()"_s);
        QTRY_VERIFY(js(u"pageArea.width"_s).toDouble() > narrow);
        for (const char *k : {"bookmarksBar", "sidebarSide", "sidebarCollapsed"})
            s->reset(QString::fromLatin1(k));
    }

    // With a graphics card this shows the real glass, without one its solid stand-in.
    void glass()
    {
        auto *s = app->part<Settings>();
        fillPages();
        const bool card = win->rendererInterface()->graphicsApi() != QSGRendererInterface::Software;
        qInfo() << "drawn by a graphics card:" << card;
        go(u"cdn.test/tall"_s);
        QVERIFY(loaded(u"Tall"_s));
        QTRY_COMPARE(win->grabWindow().pixelColor(600, 500), QColor(255, 0, 0));
        js(u"showMainMenu(menuButton)"_s);
        QTRY_COMPARE(js(u"glassOpen"_s).toInt(), card ? 1 : 0);
        shot("glass-menu");
        QTest::keyClick(win, Qt::Key_Escape);
        QTRY_COMPARE(js(u"glassOpen"_s).toInt(), 0); // and the picture is let go
        QVERIFY(js(u"frosting.sourceItem === null"_s).toBool());
        for (const char *scene : {"aurora", "peaks", "dawn", "horizon"}) {
            s->set(u"scene"_s, QString::fromLatin1(scene));
            js(u"openPage('newtab')"_s);
            shot(QByteArray("glass-").append(scene).constData());
        }
        s->set(u"theme"_s, u"light"_s);
        s->set(u"scene"_s, u"aurora"_s);
        shot("glass-light");
        QTest::mouseClick(win, Qt::LeftButton, {}, js(u"(p => Qt.point(p.x, p.y))(currentTab.mapToItem(null, currentTab.width - 40, currentTab.height - 40))"_s).toPoint());
        QTRY_VERIFY(find(u"More about looks"_s));
        shot("glass-options");
        QTest::keyClick(win, Qt::Key_Escape);
        s->reset(u"theme"_s);
        s->reset(u"scene"_s);
    }

    void mediaIsUnderControl()
    {
        go(u"cdn.test/sound"_s);
        QVERIFY(loaded(u"Sound"_s));
        QTRY_VERIFY(page(u"a.readyState"_s).toInt() > 0);
        js(u"commands.media()"_s);
        QCOMPARE(js(u"dock"_s).toString(), u"media"_s);
        const auto act = [&](const QString &call) { js(u"currentTab.media(%1, () => {})"_s.arg(call)); QTest::qWait(120); };
        act(u"'rate', 1.5"_s);
        QCOMPARE(page(u"a.playbackRate"_s).toDouble(), 1.5);
        act(u"'seek', 3"_s);
        QCOMPARE(page(u"Math.round(a.currentTime)"_s).toInt(), 3);
        act(u"'boost', 2"_s);
        act(u"'night', true"_s);
        probe->insert(u"s"_s, {});
        js(u"currentTab.media('', null, s => probe.s = s)"_s);
        QTRY_COMPARE(probe->value(u"s"_s).toMap()[u"boost"_s].toDouble(), 2.0);
        QVERIFY(probe->value(u"s"_s).toMap()[u"night"_s].toBool());
        shot("media-sound");
        go(u"cdn.test/video"_s);
        QVERIFY(loaded(u"Video"_s));
        QTRY_VERIFY(page(u"v.videoWidth"_s).toInt() > 0);
        act(u"'look', { brightness: 1.2 }"_s);
        QCOMPARE(page(u"v.style.filter"_s).toString(), u"brightness(1.2)"_s);
        act(u"'plain'"_s);
        act(u"'fill', true"_s);
        // It covers the tab although its parents clip and move it.
        QCOMPARE(page(u"(r=>[r.left,r.top,r.width===innerWidth,r.height===innerHeight])(v.getBoundingClientRect())"_s).toList(), (QVariantList{0, 0, true, true}));
        shot("media-fill");
        act(u"'fill', false"_s);
        QCOMPARE(page(u"v.getBoundingClientRect().width"_s).toInt(), 320);
        js(u"dock = ''"_s);
    }

    void removesPartsOfPages()
    {
        go(u"news.test/"_s);
        QVERIFY(loaded(u"News"_s));
        js(u"currentTab.pick()"_s);
        QTest::qWait(300);
        const QVariantList at = page(u"(r=>[r.left+30,r.top+r.height/2])(document.querySelector('.keep').getBoundingClientRect())"_s).toList();
        const QPoint point = js(u"(p => Qt.point(p.x, p.y))(currentTab.mapToItem(null, %1, %2))"_s.arg(at[0].toDouble()).arg(at[1].toDouble())).toPoint();
        QTest::mouseMove(win, point);
        QTest::qWait(150);
        QTest::mouseClick(win, Qt::LeftButton, {}, point);
        QTRY_COMPARE(js(u"currentTab.picked?.selector"_s).toString(), u"div.keep"_s);
        shot("picker");
        QVERIFY(click(u"Remove"_s));
        QTRY_COMPARE(page(u"getComputedStyle(document.querySelector('.keep')).display"_s).toString(), u"none"_s);
        QVERIFY(app->part<FilterLists>()->customRules().contains(u"news.test##div.keep"));
        QTest::qWait(1500); // rules are compiled
        js(u"reload(false)"_s);
        QTest::qWait(500);
        QVERIFY(loaded(u"News"_s));
        QTRY_COMPARE(page(u"getComputedStyle(document.querySelector('.keep')).display"_s).toString(), u"none"_s);
        app->part<FilterLists>()->removeCustomRule(u"news.test##div.keep"_s);
    }

    void sitesAsTheUserWants()
    {
        auto *s = app->part<Settings>();
        for (const char *there : {"https://www.youtube.com/watch?v=1", "https://x.com/home", "https://chatgpt.com/c/1", "https://claude.ai/chat/1", "https://gemini.google.com/app"})
            QVERIFY2(!js(u"currentTab.siteTool('%1')"_s.arg(QLatin1StringView(there))).toString().isEmpty(), there);
        for (const char *other : {"https://notyoutube.com/", "https://max.com/", "https://youtube.com.evil.test/", "https://evil.test/x.com"})
            QVERIFY2(js(u"currentTab.siteTool('%1')"_s.arg(QLatin1StringView(other))).toString().isEmpty(), other);
        go(u"cdn.test/tube"_s);
        QVERIFY(loaded(u"Tube"_s));
        s->set(u"ytShorts"_s, false);
        s->set(u"ytRelated"_s, false);
        js(u"currentTab.view.runJavaScript(currentTab.siteTool('https://www.youtube.com/'))"_s);
        const QString shows = u"['ytd-reel-shelf-renderer','#comments','#related','#keep'].map(q=>getComputedStyle(document.querySelector(q)).display!=='none')"_s;
        QTRY_COMPARE(page(shows).toList(), (QVariantList{false, true, false, true}));
        s->reset(u"ytShorts"_s);
        s->reset(u"ytRelated"_s);
    }

    void dockAndLimits()
    {
        auto *s = app->part<Settings>();
        go(u"cdn.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        js(u"openTab('%1')"_s.arg(server.url(u"news.test/three"_s)));
        QVERIFY(loaded(u"Three"_s));
        js(u"commands.control()"_s);
        QTest::qWait(300);
        shot("dock-control");
        js(u"dock = 'add'"_s);
        shot("dock-add");
        s->set(u"webPanels"_s, QVariantList{QVariantMap{{u"name"_s, u"Article"_s}, {u"url"_s, server.url(u"cdn.test/article"_s)}}});
        js(u"dock = 'web:%1'"_s.arg(server.url(u"cdn.test/article"_s)));
        QTRY_VERIFY(server.seen.contains(u"cdn.test/article"_s));
        const qsizetype times = server.seen.count(u"cdn.test/article"_s);
        QTRY_COMPARE(win->grabWindow().pixelColor(win->width() - 120, win->height() - 12 - 8), QColor(Qt::white)); // the page has no background of its own
        shot("dock-web");
        js(u"dock = ''"_s);
        js(u"dock = 'web:%1'"_s.arg(server.url(u"cdn.test/article"_s)));
        QTest::qWait(300);
        QCOMPARE(server.seen.count(u"cdn.test/article"_s), times); // it stayed open
        s->reset(u"webPanels"_s);
        js(u"dock = ''"_s);
        // A limit far too low: the tab in the background goes to sleep, the one in front stays.
        const int here = js(u"currentId"_s).toInt();
        s->set(u"ramLimit"_s, 1);
        QTRY_VERIFY_WITH_TIMEOUT(js(u"Object.values(views).some(t => t.tabId !== %1 && !t.internal && t.state === 'discarded')"_s.arg(here)).toBool(), 12000);
        QCOMPARE(js(u"currentTab.state"_s).toString(), u"active"_s);
        s->reset(u"ramLimit"_s);
        closeCurrent();
    }

    // As the import hands them over; one is out of date.
    void takesOverCookies()
    {
        const auto cookie = [](const char *name, const QString &domain, int days) {
            QNetworkCookie c(name, "yes");
            c.setDomain(domain);
            c.setPath(u"/"_s);
            c.setExpirationDate(QDateTime::currentDateTimeUtc().addDays(days));
            return c;
        };
        QCOMPARE(app->part<Profiles>()->addCookies(u"default"_s, {cookie("wide", u".jar.test"_s, 3), cookie("own", u"jar.test"_s, 3), cookie("old", u"jar.test"_s, -3)}), 2);
        QTest::qWait(400);
        go(u"jar.test/two"_s);
        QTRY_VERIFY(server.seen.contains(u"jar.test/two"_s));
        QVERIFY(loaded(u"Two"_s));
        const QByteArray sent = server.requests[u"jar.test/two"_s];
        QVERIFY2(sent.contains("wide=yes") && sent.contains("own=yes") && !sent.contains("old=yes"), sent.mid(sent.indexOf("Cookie")).simplified().constData());
        go(u"sub.jar.test/two"_s);
        QTRY_VERIFY(server.seen.contains(u"sub.jar.test/two"_s));
        QVERIFY(server.requests[u"sub.jar.test/two"_s].contains("wide=yes") && !server.requests[u"sub.jar.test/two"_s].contains("own=yes"));
        QVERIFY(loaded(u"Two"_s));
    }

    void privateIdentities()
    {
        auto *s = app->part<Settings>();
        QQuickWindow *normal = win;
        app->handle({{server.url(u"frame.test/cookie"_s)}, {}, {}, false, true});
        win = app->windows().last();
        QVERIFY(loaded(u"Cookie"_s));
        const QString first = js(u"profileName"_s).toString();
        s->set(u"privateEngine"_s, u"startpage"_s);
        js(u"commands.newTab()"_s);
        QTest::qWait(300);
        shot("private-start");
        s->reset(u"privateEngine"_s);
        // Another private window, opened beside it, knows nothing of the first.
        js(u"newIdentity()"_s);
        QTRY_COMPARE(app->windows().size(), 2);
        win = app->windows().last();
        QVERIFY(js(u"isPrivate"_s).toBool());
        QVERIFY(js(u"profileName"_s).toString() != first);
        go(u"frame.test/cookie"_s);
        QVERIFY(loaded(u"Cookie"_s));
        QVERIFY(!server.requests[u"frame.test/cookie"_s].contains("seen=1"));
        win->close();
        win = normal;
        QTRY_COMPARE(app->windows().size(), 1);
        QTest::qWait(700);
    }

    void looksLikeTheDesktop()
    {
        auto *s = app->part<Settings>();
        QTemporaryDir dir;
        QImage i(640, 400, QImage::Format_RGB32);
        for (int y = 0; y < 400; ++y)
            for (int x = 0; x < 640; ++x)
                i.setPixelColor(x, y, QColor::fromHsv((200 + x / 5) % 360, 190, 90 + y / 3));
        const QString file = dir.filePath(u"a picture #1?.png"_s);
        QVERIFY(i.save(file));
        s->set(u"backdropPicture"_s, file);
        s->set(u"backdrop"_s, u"picture"_s);
        s->set(u"scene"_s, u"glass"_s);
        js(u"openPage('newtab')"_s);
        shot("desk-newtab");
        js(u"openPage('settings/appearance')"_s);
        shot("desk-settings");
        js(u"openPage('history')"_s);
        shot("desk-history");
        s->set(u"theme"_s, u"light"_s);
        shot("desk-light");
        for (const char *k : {"theme", "backdrop", "backdropPicture", "scene"})
            s->reset(QString::fromLatin1(k));
        js(u"openPage('settings/sites')"_s);
        shot("set-sites");
        js(u"openPage('settings/import')"_s);
        shot("set-import");
        js(u"openPage('settings/appearance')"_s);
        shot("set-appearance");
    }

    // With AETHER_SHOTS: nine pictures of what follows an action, to look at the movement.
    void film()
    {
        const QString dir = qEnvironmentVariable("AETHER_SHOTS");
        if (dir.isEmpty())
            QSKIP("only for looking");
        auto *s = app->part<Settings>();
        s->reset(u"animations"_s);
        s->set(u"motion"_s, 1.6);
        QTRY_VERIFY(js(u"moves"_s).toBool());
        go(u"cdn.test/article"_s);
        QVERIFY(loaded(u"Article"_s));
        const auto take = [&](const char *name, const QString &act) {
            QTest::qWait(900);
            QList<QImage> frames;
            js(act);
            for (int i = 0; i < 9; ++i) {
                QTest::qWait(28);
                frames.append(win->grabWindow());
            }
            for (int i = 0; i < 9; ++i)
                frames[i].save(u"%1/film-%2-%3.png"_s.arg(dir, QLatin1StringView(name)).arg(i));
        };
        take("menu", u"showMainMenu(menuButton)"_s);
        QTest::keyClick(win, Qt::Key_Escape);
        take("dock", u"commands.control()"_s);
        take("dockout", u"commands.control()"_s);
        take("newtab", u"openTab('aether://newtab')"_s);
        take("closetab", u"closeTab(currentId)"_s);
        take("toast", u"toast('Bookmarked', 'good', 'Undo', () => {})"_s);
        s->set(u"tabLayout"_s, u"top"_s);
        QTest::qWait(500);
        take("rail", u"side.panel = 'bookmarks'"_s);
        take("railout", u"side.panel = ''"_s);
        js(u"openPage('settings/appearance')"_s);
        take("section", u"openPage('settings/sites')"_s);
        for (const char *k : {"tabLayout", "motion"})
            s->reset(QString::fromLatin1(k));
        s->set(u"animations"_s, false);
    }

    // Everything else runs without animations. Here they are on, and get interrupted.
    void motion()
    {
        auto *s = app->part<Settings>();
        s->reset(u"animations"_s);
        QTRY_VERIFY(js(u"moves"_s).toBool());
        go(u"cdn.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        // How often the page is laid out anew while something slides beside it.
        const auto resizes = [&](const std::function<void()> &act, QList<double> *seen = nullptr) {
            QSignalSpy spy(js(u"currentTab.view"_s).value<QQuickItem *>(), &QQuickItem::widthChanged);
            act();
            for (int i = 0; i < 50; ++i) {
                QTest::qWait(12);
                if (seen)
                    seen->append(js(u"side.width"_s).toDouble());
            }
            return spy.count();
        };
        for (const char *layout : {"side", "top"}) {
            s->set(u"tabLayout"_s, QString::fromLatin1(layout));
            QTest::qWait(700);
            QList<double> widths;
            const double before = js(u"side.width"_s).toDouble();
            QCOMPARE(resizes([&] { s->set(u"sidebarCollapsed"_s, true); }, &widths), 1);
            QVERIFY(widths.last() < before);
            QVERIFY(std::any_of(widths.begin(), widths.end(), [&](double w) { return w < before - 1 && w > widths.last() + 1; })); // it did slide
            QCOMPARE(js(u"pageArea.x"_s).toDouble(), js(u"side.width"_s).toDouble());
            QCOMPARE(resizes([&] { s->set(u"sidebarCollapsed"_s, false); }), 1);
            QCOMPARE(resizes([&] { js(u"commands.control()"_s); }), 1);
            QVERIFY(js(u"dockBox.visible && dockBox.opacity === 1"_s).toBool());
            QVERIFY(js(u"dockBox.x + dockBox.width <= width"_s).toBool());
            QCOMPARE(resizes([&] { js(u"commands.control()"_s); }), 1);
            QVERIFY(!js(u"dockBox.visible"_s).toBool());
        }
        s->reset(u"tabLayout"_s);
        // Tabs come, go and move faster than they can be shown.
        const auto rows = [&] {
            QList<QQuickItem *> out;
            const auto walk = [&](auto &self, QQuickItem *in) -> void {
                for (QQuickItem *c : in->childItems()) {
                    if (!c->isVisible()) // the other arrangement
                        continue;
                    if (c->property("openness").isValid() && c->property("stripWidth").isValid())
                        out.append(c);
                    self(self, c);
                }
            };
            walk(walk, win->contentItem());
            return out;
        };
        for (const char *layout : {"side", "top"}) {
            s->set(u"tabLayout"_s, QString::fromLatin1(layout));
            QTest::qWait(500);
            const int first = js(u"currentId"_s).toInt();
            for (int i = 0; i < 6; ++i) {
                js(u"openTab('aether://newtab')"_s);
                QTest::qWait(40);
                if (i % 2)
                    js(u"closeTab(currentId)"_s);
                QTest::qWait(30);
            }
            js(u"for (const id of tabs.idsIn(tabs.workspace).slice(0, 3)) tabs.setGroup(id, 'G')"_s);
            js(u"tabs.foldGroup('G', true)"_s);
            QTest::qWait(60);
            js(u"tabs.foldGroup('G', false)"_s);
            QTest::qWait(900);
            const QList<QQuickItem *> now = rows();
            QCOMPARE(now.size(), tabs()->countIn(tabs()->workspace())); // those closed are gone
            for (QQuickItem *r : now) {
                QCOMPARE(r->opacity(), 1.0);
                QCOMPARE(r->scale(), 1.0);
                QCOMPARE(r->property("openness").toDouble(), 1.0);
                QVERIFY(r->width() > 40 && r->height() > 30);
            }
            // None lies on another.
            QSignalSpy frames(win, &QQuickWindow::frameSwapped);
            const auto overlaps = [&] {
                QString out;
                win->grabWindow(); // rows are placed when a frame is drawn, and a hidden window gets none
                const auto drawn = [](QQuickItem *r) { return r->mapRectToScene(r->childItems().first()->mapRectToItem(r, r->childItems().first()->boundingRect())); };
                for (QQuickItem *a : rows())
                    for (QQuickItem *b : rows())
                        if (a < b && drawn(a).adjusted(3, 3, -3, -3).intersects(drawn(b)))
                            QDebug(&out) << drawn(a) << drawn(b);
                return out;
            };
            js(u"toast('x')"_s); // something to draw
            QTest::qWait(300);
            if (frames.isEmpty())
                qInfo("%s: the window gets no frames", layout);
            QVERIFY2(overlaps().isEmpty(), qPrintable(overlaps()));
            // So many that they get narrower, then several go at once.
            for (int i = 0; i < 12; ++i)
                js(u"openTab('aether://newtab')"_s);
            QTest::qWait(100);
            js(u"for (const id of tabs.idsIn(tabs.workspace).slice(4, 9)) closeTab(id)"_s);
            QTest::qWait(60);
            js(u"tabs.move(currentId, 2)"_s);
            QTest::qWait(900);
            QVERIFY2(overlaps().isEmpty(), qPrintable(overlaps()));
            shot(QByteArray("motion-").append(layout).constData());
            js(u"closeAll(tabs.idsIn(tabs.workspace).filter(id => id !== %1))"_s.arg(first));
            QTest::qWait(400);
            js(u"tabs.setGroup(%1, '')"_s.arg(first));
        }
        s->reset(u"tabLayout"_s);
        // Pages and sections arrive whole, also when the next one comes at once.
        js(u"openPage('settings/appearance')"_s);
        for (const char *part : {"layout", "sites", "privacy", "appearance"}) {
            js(u"openPage('settings/%1')"_s.arg(QLatin1StringView(part)));
            QTest::qWait(50);
        }
        QTest::qWait(700);
        const auto faded = [&] {
            QStringList out;
            const auto walk = [&](auto &self, QQuickItem *in) -> void {
                for (QQuickItem *c : in->childItems())
                    if (c->isVisible()) {
                        if (c->inherits("QQuickLoader") && c->opacity() < 1)
                            out.append(QString::fromLatin1(c->metaObject()->className()) + QString::number(c->opacity()));
                        self(self, c);
                    }
            };
            walk(walk, win->contentItem());
            return out;
        };
        QVERIFY2(faded().isEmpty(), qPrintable(faded().join(u' ')));
        shot("motion-settings");
        // Messages leave by themselves, menus and the find bar come and go.
        js(u"toast('one'); toast('two', 'good', 'Undo', () => probe.undone = true)"_s);
        QTest::qWait(600);
        QVERIFY(click(u"Undo"_s));
        QCOMPARE(probe->value(u"undone"_s).toBool(), true);
        QTRY_VERIFY(!find(u"Undo"_s));
        js(u"showMainMenu(menuButton)"_s);
        QTest::qWait(500);
        shot("motion-menu");
        QTest::keyClick(win, Qt::Key_Escape);
        go(u"cdn.test/two"_s);
        QVERIFY(loaded(u"Two"_s));
        js(u"commands.find()"_s);
        QTRY_VERIFY(js(u"find.visible && find.opacity === 1"_s).toBool());
        js(u"find.close()"_s);
        QTRY_VERIFY(!js(u"find.visible"_s).toBool());
        for (const char *style : {"lively", "fade"}) {
            s->set(u"motionStyle"_s, QString::fromLatin1(style));
            QCOMPARE(resizes([&] { js(u"commands.media()"_s); }), 1);
            QCOMPARE(resizes([&] { js(u"commands.media()"_s); }), 1);
        }
        s->reset(u"motionStyle"_s);
        s->set(u"animations"_s, false);
    }

    void linksAreLoadedAhead()
    {
        // The engine does this only on secure sites; this computer counts as one.
        go(u"127.0.0.1/ahead"_s);
        QVERIFY(loaded(u"Ahead"_s));
        const auto rest = [&](int y) {
            QTest::mouseMove(win, js(u"(p => Qt.point(p.x, p.y))(currentTab.mapToItem(null, 60, %1))"_s.arg(y)).toPoint());
            QTest::qWait(700);
        };
        rest(300);
        rest(100);
        rest(180);
        QVERIFY(!server.seen.contains(u"127.0.0.1/query"_s));  // may do something
        QVERIFY(!server.seen.contains(u"127.0.0.1/logout"_s)); // surely does
        rest(20);
        QTRY_VERIFY(server.seen.contains(u"127.0.0.1/plain"_s));
        QCOMPARE(js(u"currentTab.title"_s).toString(), u"Ahead"_s);
        server.seen.clear();
        app->part<Settings>()->set(u"loadAhead"_s, false);
        go(u"127.0.0.1/two"_s);
        QVERIFY(loaded(u"Two"_s));
        go(u"127.0.0.1/ahead"_s);
        QVERIFY(loaded(u"Ahead"_s));
        rest(300);
        rest(20);
        QVERIFY(!server.seen.contains(u"127.0.0.1/plain"_s));
        app->part<Settings>()->reset(u"loadAhead"_s);
    }

    // Every page with something on it, in windows down to the smallest.
    void pagesFitTheWindow_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<bool>("sidebar"); // opened by hand where it is slim by itself
        QTest::newRow("full") << QSize(1360, 860) << false;
        QTest::newRow("small") << QSize(640, 480) << false;
        QTest::newRow("tiny") << QSize(640, 700) << true; // with the tabs in the sidebar
    }
    void pagesFitTheWindow()
    {
        fillPages();
        QFETCH(QSize, size);
        QFETCH(bool, sidebar);
        app->part<Settings>()->set(u"tabLayout"_s, sidebar ? u"side"_s : u"top"_s);
        const QByteArray label = QTest::currentDataTag();
        QStringList bad;
        win->resize(size);
        QTRY_COMPARE(js(u"cramped"_s).toBool(), size.width() < 820);
        QCOMPARE(js(u"sidebarWanted"_s).toBool(), false);
        if (sidebar)
            js(u"commands.toggleSidebar()"_s);
            for (const char *p : {"newtab", "history", "bookmarks", "reading", "downloads", "shield", "shield/sites", "shield/lists", "shield/rules", "shield/log", "performance",
                                  "settings/appearance", "settings/layout", "settings/newtab", "settings/general", "settings/search", "settings/privacy", "settings/performance", "settings/workspaces", "settings/shortcuts", "settings/about",
                                  "settings/shield", "settings/scripts", "settings/downloads", "settings/passwords", "settings/sessions", "settings/assistant", "settings/extensions", "settings/advanced"}) {
                js(u"openPage('%1')"_s.arg(QString::fromLatin1(p)));
                QTest::qWait(120);
                for (const QString &m : misfits(js(u"currentTab"_s).value<QQuickItem *>(), js(u"currentTab"_s).value<QQuickItem *>()))
                    bad.append(QString::fromLatin1(p) + u": "_s + m);
                shot((label + '-' + QByteArray(p).replace('/', '-')).constData());
            }
        win->resize(1360, 860);
        app->part<Settings>()->reset(u"tabLayout"_s);
        bad.removeDuplicates();
        QVERIFY2(bad.isEmpty(), qPrintable(u'\n' + bad.join(u'\n')));
    }

    // An update draws what changed; it does not build the rows again.
    void updatesKeepTheRows()
    {
        fillPages();
        for (const char *p : {"shield", "shield/log"}) {
            js(u"openPage('%1')"_s.arg(QString::fromLatin1(p)));
            QTest::qWait(300);
            const auto rows = [&] {
                QList<QQuickItem *> all;
                const auto walk = [&](auto &&self, QQuickItem *in) -> void {
                    for (QQuickItem *c : in->childItems()) {
                        if (c->inherits("QQuickText"))
                            all.append(c);
                        self(self, c);
                    }
                };
                walk(walk, js(u"currentTab"_s).value<QQuickItem *>());
                return all;
            };
            const auto before = rows();
            QStringList texts;
            for (QQuickItem *i : before)
                texts.append(i->property("text").toString());
            QVERIFY(before.size() > 20);
            QElapsedTimer t;
            t.start();
            for (int i = 0; i < 100; ++i) {
                app->part<Shield>()->shouldBlock({.url = QUrl(u"https://ads.test/late-%1.js"_s.arg(i)), .page = QUrl(u"https://site-1.test/"_s), .category = u"script"_s, .type = "script"});
                Q_EMIT app->part<Shield>()->activity();
                QCoreApplication::processEvents();
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            }
            qInfo().noquote() << p << "update takes" << t.nsecsElapsed() / 100000 << "us";
            // New rows come in at the front of the log; the others are the same ones as before.
            const auto after = rows();
            const auto same = std::count_if(before.cbegin(), before.cend(), [&](QQuickItem *i) { return after.contains(i); });
            QStringList lost;
            for (qsizetype i = 0; i < before.size(); ++i)
                if (!after.contains(before[i]))
                    lost.append(texts[i]);
            QVERIFY2(QByteArray(p) == "shield/log" || lost.isEmpty(), qPrintable(lost.join(u" | ")));
            QVERIFY2(same * 10 >= before.size(), p);
        }
    }

    void activityFollowsTheFilter()
    {
        fillPages();
        auto *shield = app->part<Shield>();
        shield->shouldBlock({.url = QUrl(u"https://plain.test/picture.png"_s), .page = QUrl(u"https://plain.test/"_s), .category = u"image"_s, .type = "image"});
        js(u"openPage('shield/log')"_s);
        const auto lines = [&] { // host names that are listed
            QSet<QString> found;
            const auto walk = [&](auto &&self, QQuickItem *in) -> void {
                for (QQuickItem *c : in->childItems()) {
                    if (c->inherits("QQuickText") && c->isVisible() && c->property("text").toString().endsWith(u".test"))
                        found.insert(c->property("text").toString());
                    self(self, c);
                }
            };
            walk(walk, js(u"currentTab"_s).value<QQuickItem *>());
            return found;
        };
        QTRY_VERIFY(lines().contains(u"tracker.test"_s));
        QVERIFY(!lines().contains(u"plain.test"_s));
        QVERIFY(click(u"All"_s));
        QTRY_VERIFY(lines().contains(u"plain.test"_s));
        QVERIFY(click(u"Scripts"_s));
        QTRY_VERIFY(lines().contains(u"ads.test"_s) && !lines().contains(u"plain.test"_s) && !lines().contains(u"tracker.test"_s));
        shield->shouldBlock({.url = QUrl(u"https://newest.ads.test/x.js"_s), .page = QUrl(u"https://site-1.test/"_s), .category = u"script"_s, .type = "script"});
        QTRY_VERIFY(lines().contains(u"newest.ads.test"_s));
        QVERIFY(click(u"Clear"_s));
        QTRY_VERIFY(!lines().contains(u"ads.test"_s));
        js(u"openPage('shield/sites')"_s);
        QTRY_VERIFY(lines().contains(u"shop.test"_s) && lines().contains(u"news.test"_s));
        QVERIFY(click(u"Remove"_s)); // the first of the list
        QTRY_COMPARE(app->part<SiteRules>()->list().size(), 2);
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
