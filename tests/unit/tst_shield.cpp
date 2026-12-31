// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "privacy/FilterLists.h"
#include "privacy/Permissions.h"
#include "privacy/Shield.h"
#include "privacy/SiteRules.h"
#include "storage/Database.h"
#include "storage/Settings.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestShield : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    std::unique_ptr<Database> db;
    std::unique_ptr<Settings> settings;
    std::unique_ptr<SiteRules> rules;
    std::unique_ptr<FilterLists> lists;
    std::unique_ptr<Shield> shield;

    void put(const char *name, const QByteArray &text)
    {
        QDir().mkpath(dir.filePath(u"filters"_s));
        QFile f(dir.filePath(u"filters/"_s + QString::fromLatin1(name) + u".txt"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(text);
    }
    Shield::Verdict ask(const char *url, const char *page = "https://news.example/", const char *category = "script",
                        const char *type = "script")
    {
        return shield->decide({QUrl(QString::fromLatin1(url)), QUrl(QString::fromLatin1(page)),
                               QString::fromLatin1(category), type, "GET", false});
    }

private Q_SLOTS:
    void init()
    {
        put("easylist", "||ads.example^\n||popads.example^$popup\n||bait.example^$document\n"
                        "news.example##.promo\n##.generic-ad\n");
        put("easyprivacy", "||tracker.example^$third-party\n");
        put("fanboy-social", "||social.example^\n");
        put("custom-rules", "@@||ads.example/needed.js\n||mine.example^\n");
        db = std::make_unique<Database>(u":memory:"_s);
        settings = std::make_unique<Settings>(db.get());
        settings->set(u"autoUpdateLists"_s, false); // tests stay offline
        rules = std::make_unique<SiteRules>(db.get());
        lists = std::make_unique<FilterLists>(db.get(), settings.get(), dir.path(), dir.filePath(u"cache"_s));
        shield = std::make_unique<Shield>(db.get(), settings.get(), rules.get(), lists.get());
        QSignalSpy spy(lists.get(), &FilterLists::enginesChanged);
        lists->start();
        QVERIFY(spy.wait(5000));
        QCOMPARE(lists->engines().size(), 4);
    }
    void cleanup()
    {
        shield.reset();
        lists.reset();
        rules.reset();
        settings.reset();
        db.reset();
    }

    void listsAndReasons()
    {
        QCOMPARE(ask("https://ads.example/a.js").reason, Shield::Ad);
        QCOMPARE(ask("https://tracker.example/t.js").reason, Shield::Tracker);
        QVERIFY(!ask("https://tracker.example/t.js", "https://www.tracker.example/").block);
        QCOMPARE(ask("https://social.example/like.js").reason, Shield::Social);
        QCOMPARE(ask("https://mine.example/x.png", "https://news.example/", "image", "image").reason, Shield::Custom);
        QVERIFY(!ask("https://ads.example/needed.js").block); // own exception beats EasyList
        QVERIFY(!ask("https://cdn.example/lib.js").block);
    }

    void levels()
    {
        settings->set(u"shieldLevel"_s, u"strict"_s);
        QCOMPARE(ask("https://cdn.example/lib.js").reason, Shield::Script);
        QVERIFY(!ask("https://static.news.example/lib.js").block); // same registrable domain
        QVERIFY(!ask("https://cdn.example/a.png", "https://news.example/", "image", "image").block);
        settings->set(u"shieldLevel"_s, u"off"_s);
        QVERIFY(!ask("https://ads.example/a.js").block);
        // Workspace over global, site over workspace.
        shield->beginPage(QUrl(u"https://news.example/"_s), false, u"strict"_s);
        QVERIFY(ask("https://cdn.example/lib.js").block);
        rules->set(u"news.example"_s, u"*"_s, u"shield"_s, u"off"_s, true);
        QVERIFY(!ask("https://ads.example/a.js").block);
        QVERIFY(ask("https://cdn.example/lib.js").block == false);
        rules->clearTemporary();
        QVERIFY(ask("https://cdn.example/lib.js").block);
        shield->beginPage(QUrl(u"https://news.example/"_s), false, u"default"_s);
        QVERIFY(!ask("https://ads.example/a.js").block);
    }

    void siteRules()
    {
        rules->set(u"news.example"_s, u"@3p"_s, u"script"_s, u"block"_s, false);
        QCOMPARE(ask("https://cdn.example/lib.js").reason, Shield::Script);
        QVERIFY(!ask("https://news.example/own.js").block);
        QVERIFY(!ask("https://cdn.example/lib.js", "https://other.example/").block);
        rules->set(u"news.example"_s, u"cdn.example"_s, u"script"_s, u"allow"_s, true); // more specific
        QVERIFY(!ask("https://cdn.example/lib.js").block);
        QVERIFY(ask("https://cdn2.example/lib.js").block);
        rules->set(u"news.example"_s, u"ads.example"_s, u"*"_s, u"allow"_s, false);     // beats the lists
        QVERIFY(!ask("https://ads.example/a.js").block);
        rules->set(u"*"_s, u"*"_s, u"font"_s, u"block"_s, false);
        QCOMPARE(ask("https://fonts.example/f", "https://any.example/", "font", "font").reason, Shield::Rule);
        rules->resetSite(u"news.example"_s);
        QVERIFY(ask("https://ads.example/a.js").block);
        QVERIFY(!ask("https://cdn.example/lib.js").block);

        // Only permanent rules survive a restart.
        rules->set(u"a.example"_s, u"x.example"_s, u"script"_s, u"block"_s, false);
        rules->set(u"a.example"_s, u"y.example"_s, u"script"_s, u"block"_s, true);
        SiteRules again(db.get());
        QCOMPARE(again.list(u"a.example"_s).size(), 1);
        QTest::ignoreMessage(QtWarningMsg, "rejected site rule script=maybe");
        rules->set(u"a.example"_s, u"*"_s, u"script"_s, u"maybe"_s, false);
        QCOMPARE(rules->exact(u"a.example"_s, u"*"_s, u"script"_s), QString());
    }

    void javaScript()
    {
        const QUrl page(u"https://www.news.example/"_s);
        QVERIFY(shield->javaScriptAllowed(page));
        rules->set(u"*"_s, u"*"_s, u"javascript"_s, u"block"_s, false);
        QVERIFY(!shield->javaScriptAllowed(page));
        rules->set(u"news.example"_s, u"*"_s, u"javascript"_s, u"allow"_s, true);
        QVERIFY(shield->javaScriptAllowed(page));
    }

    void counting()
    {
        const QUrl page(u"https://news.example/"_s);
        shield->beginPage(page, false, {});
        const Shield::Request ad{QUrl(u"https://ads.example/a.js"_s), page, u"script"_s, "script", "GET", false};
        QVERIFY(shield->shouldBlock(ad));
        QVERIFY(!shield->shouldBlock({QUrl(u"https://news.example/a.js"_s), page, u"script"_s, "script", "GET", false}));
        Shield::Request hidden = ad;
        hidden.isPrivate = true;
        hidden.page = QUrl(u"https://hidden.example/"_s);
        QVERIFY(shield->shouldBlock(hidden));
        QCOMPARE(shield->blockedOn(page, false), 1);
        QCOMPARE(shield->report(page, false)[u"domains"_s].toList().size(), 2);
        QCOMPARE(shield->totals()[u"ads"_s].toInt(), 2);
        for (const QVariant &e : shield->log({}, 100))
            QVERIFY(e.toMap()[u"site"_s] != u"hidden.example"_s);
        QCOMPARE(shield->blockedOn(hidden.page, true), 1);
        shield->forgetPrivate();
        QCOMPARE(shield->blockedOn(hidden.page, true), 0);
        shield->flush();
        Shield again(db.get(), settings.get(), rules.get(), lists.get());
        QCOMPARE(again.totals()[u"blocked"_s].toInt(), 2);
        QCOMPARE(again.daily(7).last().toMap()[u"count"_s].toInt(), 2);
    }

    void navigation()
    {
        const QUrl from(u"https://news.example/"_s);
        QVERIFY(shield->isUnwantedNavigation(QUrl(u"https://popads.example/"_s), from, true));
        QVERIFY(shield->isUnwantedNavigation(QUrl(u"https://bait.example/x"_s), from, false));
        QVERIFY(!shield->isUnwantedNavigation(QUrl(u"https://good.example/"_s), from, true));
        settings->set(u"blockRedirects"_s, false);
        QVERIFY(!shield->isUnwantedNavigation(QUrl(u"https://bait.example/x"_s), from, false));
    }

    // Between everything and nothing: trackers stay out, the page stays whole.
    void gentleKeepsPagesWhole()
    {
        const QUrl page(u"https://news.example/"_s);
        const bool ad = ask("https://ads.example/ad.js").block, tracker = ask("https://tracker.example/t.js").block;
        rules->set(u"news.example"_s, u"*"_s, u"shield"_s, u"gentle"_s, true);
        QCOMPARE(shield->levelFor(page), u"gentle"_s);
        QVERIFY(!ask("https://ads.example/ad.js").block);
        QCOMPARE(ask("https://tracker.example/t.js").block, tracker);
        QVERIFY(ad);
        QVERIFY(shield->pageScript(page).isEmpty() && shield->cosmeticScript(page).isEmpty());
        rules->resetSite(u"news.example"_s);
    }

    // X may refuse a sign-in when the values are altered. Blocking is not affected.
    void xGetsRealValues()
    {
        const QString script = shield->fingerprintScript();
        QVERIFY(script.contains(u"[\"x.com\",\"twitter.com\"]"_s));
        QCOMPARE(shield->levelFor(QUrl(u"https://x.com/"_s)), u"standard"_s);
        rules->set(u"news.example"_s, u"*"_s, u"shield"_s, u"gentle"_s, true);
        QVERIFY(shield->fingerprintScript().contains(u"[\"x.com\",\"twitter.com\",\"news.example\"]"_s));
        rules->resetSite(u"news.example"_s);
    }

    void singleScripts()
    {
        const QUrl page(u"https://news.example/"_s);
        shield->beginPage(page, false, {});
        shield->shouldBlock({.url = QUrl(u"https://cdn.example/a/widget.js?v=3"_s), .page = page, .category = u"script"_s, .type = "script"});
        const QVariantList seen = shield->scriptsOn(page, false);
        QCOMPARE(seen.size(), 1);
        QCOMPARE(seen[0].toMap()[u"url"_s].toString(), u"https://cdn.example/a/widget.js"_s);
        const QString rule = u"||cdn.example/a/widget.js^$script,domain=news.example"_s;
        lists->addCustomRule(rule);
        QTRY_VERIFY(ask("https://cdn.example/a/widget.js?v=4").block);
        QVERIFY(!ask("https://cdn.example/a/other.js").block);
        QVERIFY(!ask("https://cdn.example/a/widget.js", "https://else.example/").block);
        lists->removeCustomRule(rule);
        QTRY_VERIFY(!ask("https://cdn.example/a/widget.js").block);
        QVERIFY(!lists->customRules().contains(u"widget"));
    }

    void cosmetics()
    {
        const QUrl page(u"https://news.example/"_s);
        QVERIFY(shield->cosmeticScript(page).contains(u".promo{display:none"));
        QVERIFY(shield->cosmeticScript(QUrl(u"https://else.example/"_s)).isEmpty());
        const QVariantMap found{{u"classes"_s, QStringList{u"generic-ad"_s, u"x"_s}}, {u"ids"_s, QStringList()}};
        QVERIFY(shield->genericScript(page, found).contains(u".generic-ad{"));
        settings->set(u"cosmeticFiltering"_s, false);
        QVERIFY(shield->cosmeticScript(page).isEmpty());
    }

    void httpsFirst()
    {
        QCOMPARE(shield->upgrade(QUrl(u"http://a.example/x"_s)), QUrl(u"https://a.example/x"_s));
        QVERIFY(shield->wasUpgraded(QUrl(u"https://a.example/"_s)));
        for (const QString &u : {u"http://localhost/"_s, u"http://192.168.0.1/"_s, u"http://nas/"_s, u"http://a.example:8080/"_s,
                                 u"https://a.example/"_s, u"http://printer.local/"_s})
            QVERIFY2(shield->upgrade(QUrl(u)).isEmpty(), qPrintable(u));
        shield->allowHttp(u"a.example"_s);
        QVERIFY(shield->upgrade(QUrl(u"http://a.example/x"_s)).isEmpty());
    }

    void cookies()
    {
        const QUrl page(u"https://www.news.example/"_s), other(u"https://t.example/"_s);
        QVERIFY(shield->acceptCookie(page, page, false));
        QVERIFY(!shield->acceptCookie(page, other, true));
        rules->set(u"news.example"_s, u"*"_s, u"cookies"_s, u"allow"_s, true);
        QVERIFY(shield->acceptCookie(page, other, true));
        rules->set(u"news.example"_s, u"*"_s, u"cookies"_s, u"block"_s, true);
        QVERIFY(!shield->acceptCookie(page, page, false));
        rules->clearAll();
        rules->set(u"news.example"_s, u"*"_s, u"shield"_s, u"off"_s, true);
        QVERIFY(shield->acceptCookie(page, other, true));
        settings->set(u"blockThirdPartyCookies"_s, false);
        QVERIFY(shield->acceptCookie(QUrl(u"https://x.example"_s), other, true));
    }

    void listValidation()
    {
        QByteArray good = "[Adblock Plus 2.0]\n";
        for (int i = 0; i < 1200; ++i)
            good += "||a" + QByteArray::number(i) + ".example^\n";
        int n = 0;
        QVERIFY(FilterLists::refuse(good, 0, &n).isEmpty());
        QCOMPARE(n, 1200);
        QVERIFY(!FilterLists::refuse(good, 5000).isEmpty()); // lost most of its rules
        QVERIFY(!FilterLists::refuse("<!DOCTYPE html><p>404", 0).isEmpty());
        QVERIFY(!FilterLists::refuse("", 0).isEmpty());
        QVERIFY(!lists->addList(u"http://a.example/l.txt"_s, u"ads"_s).isEmpty()); // https only
        QCOMPARE(lists->checkRules(u"||a^\n||b.example^$nonsenseoption\n! c"_s).size(), 1);
    }

    void customRulesTakeEffect()
    {
        QSignalSpy spy(lists.get(), &FilterLists::enginesChanged);
        lists->addCustomRule(u"||cdn.example^"_s);
        QVERIFY(spy.wait(5000));
        QCOMPARE(ask("https://cdn.example/lib.js").reason, Shield::Custom);
    }

    void permissions()
    {
        Permissions p(db.get(), settings.get());
        const QUrl site(u"https://meet.example/room?x=1"_s);
        const QStringList both{u"Camera"_s, u"Microphone"_s};
        QCOMPARE(p.decide(u"default"_s, site, both), u"ask"_s);
        p.remember(u"default"_s, site, {u"Camera"_s}, true);
        QCOMPARE(p.decide(u"default"_s, site, both), u"ask"_s);
        p.remember(u"default"_s, site, {u"Microphone"_s}, true);
        QCOMPARE(p.decide(u"default"_s, QUrl(u"https://meet.example/other"_s), both), u"allow"_s);
        QCOMPARE(p.decide(u"work"_s, site, both), u"ask"_s); // per profile
        p.remember(u"default"_s, site, {u"Microphone"_s}, false);
        QCOMPARE(p.decide(u"default"_s, site, both), u"block"_s);
        p.remember(u"@private"_s, site, both, true);
        QCOMPARE(db->scalar(u"SELECT count(*) FROM permissions WHERE profile='@private'"_s).toInt(), 0);
        p.forgetProfile(u"@private"_s);
        QCOMPARE(p.decide(u"@private"_s, site, both), u"ask"_s);
        settings->set(u"permLocation"_s, u"block"_s);
        QCOMPARE(p.decide(u"default"_s, site, {u"Location"_s}), u"block"_s);
        QCOMPARE(p.decide(u"default"_s, site, {}), u"block"_s);
    }
};

QTEST_GUILESS_MAIN(TestShield)
#include "tst_shield.moc"
