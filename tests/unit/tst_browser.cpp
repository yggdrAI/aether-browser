// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "platform/Vault.h"
#include "platform/Desktop.h"
#include "browser/AddressResolver.h"
#include "browser/Importer.h"
#include "browser/Library.h"
#include "browser/Profiles.h"
#include "browser/Shortcuts.h"
#include "browser/Suggestions.h"
#include "browser/TabModel.h"
#include "browser/Workspaces.h"
#include "downloads/Downloads.h"
#include "storage/Database.h"
#include "storage/Settings.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QImage>
#include <QJSEngine>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QDateTime>
#include <QJsonObject>
#include <QTest>

using namespace Qt::StringLiterals;

class TestBrowser : public QObject
{
    Q_OBJECT
    Database db{u":memory:"_s};
    Settings settings{&db};

private Q_SLOTS:
    void address_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("expected"); // "?" for a search
        QTest::newRow("host") << u"example.com"_s << u"https://example.com"_s;
        QTest::newRow("path") << u"example.com/a?b=c#d"_s << u"https://example.com/a?b=c#d"_s;
        QTest::newRow("scheme kept") << u"http://example.com/"_s << u"http://example.com/"_s;
        QTest::newRow("localhost") << u"localhost:8080/x"_s << u"http://localhost:8080/x"_s;
        QTest::newRow("name and port") << u"nas:5000"_s << u"http://nas:5000"_s;
        QTest::newRow("ipv4") << u"192.168.1.1"_s << u"http://192.168.1.1"_s;
        QTest::newRow("ipv6") << u"[::1]:3000"_s << u"http://[::1]:3000"_s;
        QTest::newRow("international") << u"müller.de"_s << u"https://müller.de"_s;
        QTest::newRow("internal") << u"aether://settings"_s << u"aether://settings"_s;
        QTest::newRow("mail") << u"mailto:a@b.example"_s << u"mailto:a@b.example"_s;
        QTest::newRow("words") << u"how to cook rice"_s << u"?"_s;
        QTest::newRow("one word") << u"weather"_s << u"?"_s;
        QTest::newRow("version") << u"3.14"_s << u"?"_s;
        QTest::newRow("not an ip") << u"999.1.1.1"_s << u"?"_s;
        QTest::newRow("question") << u"what is example.com"_s << u"?"_s;
        QTest::newRow("script") << u"javascript:alert(1)"_s << u"?"_s;
        QTest::newRow("missing file") << u"/no/such/file"_s << u"?"_s;
        QTest::newRow("folder") << u"/usr"_s << u"file:///usr"_s;
        QTest::newRow("mail address") << u"me@example.com"_s << u"?"_s;
    }
    void address()
    {
        QFETCH(QString, input);
        QFETCH(QString, expected);
        AddressResolver r(&settings);
        const QUrl url = r.resolve(input);
        if (expected == u"?") {
            QVERIFY(r.asAddress(input).isEmpty());
            QCOMPARE(url.host(), u"www.google.com"_s);
            QCOMPARE(QUrl::fromPercentEncoding(url.query(QUrl::FullyEncoded).toLatin1()), u"q="_s + input);
        } else {
            QCOMPARE(url, QUrl(expected));
        }
    }

    void searchEngines()
    {
        AddressResolver r(&settings);
        QCOMPARE(r.resolve(u"!w black holes & co"_s).toString(QUrl::FullyEncoded),
                 u"https://en.wikipedia.org/w/index.php?search=black%20holes%20%26%20co"_s);
        QVERIFY(!r.addEngine(u"X"_s, u""_s, u"https://x.example/"_s).isEmpty());
        QVERIFY(!r.addEngine(u"X"_s, u"w"_s, u"https://x.example/?q=%s"_s).isEmpty());
        QVERIFY(r.addEngine(u"X"_s, u"x"_s, u"https://x.example/?q=%s"_s).isEmpty());
        QCOMPARE(r.resolve(u"!x a"_s), QUrl(u"https://x.example/?q=a"_s));
        settings.set(u"searchEngine"_s, u"custom-x"_s);
        QCOMPARE(r.engineName(), u"X"_s);
        r.removeEngine(u"custom-x"_s);
        QCOMPARE(r.engineName(), u"Google"_s);
    }

    void tabs()
    {
        TabModel m;
        QAbstractItemModelTester tester(&m);
        m.setWorkspace(u"a"_s);
        const int t1 = m.add(QUrl(u"https://1.example"_s), u"default"_s);
        const int t2 = m.add(QUrl(u"https://2.example"_s), u"default"_s);
        const int t3 = m.add(QUrl(u"https://3.example"_s), u"default"_s, false, t1);
        const int other = m.add(QUrl(u"https://o.example"_s), u"default"_s, true, 0, u"b"_s);
        QCOMPARE(m.idsIn(u"a"_s), (QList{t1, t3, t2}));
        QCOMPARE(m.current(), t2);
        QCOMPARE(m.get(other, u"workspace"_s).toString(), u"b"_s);

        m.step(1);
        QCOMPARE(m.current(), t1);
        m.step(-1);
        QCOMPARE(m.current(), t2);
        m.move(t2, 0);
        QCOMPARE(m.idsIn(u"a"_s), (QList{t2, t1, t3}));
        m.set(t3, u"pinned"_s, true);
        QCOMPARE(m.idsIn(u"a"_s), (QList{t3, t2, t1}));
        m.move(t1, 0); // cannot go above the pinned one
        QCOMPARE(m.idsIn(u"a"_s), (QList{t3, t1, t2}));

        m.setCurrent(t1);
        m.close(t1);
        QCOMPARE(m.current(), t2);
        const int back = m.reopenClosed();
        QCOMPARE(m.idsIn(u"a"_s), (QList{t3, back, t2}));
        QCOMPARE(m.current(), back);
        QCOMPARE(m.get(m.duplicate(back), u"url"_s).toUrl(), QUrl(u"https://1.example"_s));

        m.moveToWorkspace(t2, u"b"_s, u"work"_s);
        QCOMPARE(m.countIn(u"b"_s), 2);
        QCOMPARE(m.get(m.idsIn(u"b"_s).last(), u"profile"_s).toString(), u"work"_s);
        QCOMPARE(m.closedCount(), 0);
    }

    void closingTheLastTab()
    {
        TabModel m;
        m.setWorkspace(u"a"_s);
        QSignalSpy spy(&m, &TabModel::workspaceEmptied);
        m.close(m.add({}, u"default"_s));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(m.current(), 0);
        QCOMPARE(m.closedCount(), 0); // empty tabs are not worth keeping
    }

    void sessionRoundTrip()
    {
        TabModel m;
        m.setWorkspace(u"a"_s);
        m.add(QUrl(u"https://1.example"_s), u"default"_s);
        const int t2 = m.add(QUrl(u"https://2.example"_s), u"default"_s);
        m.add(QUrl(u"https://3.example"_s), u"default"_s);
        m.add(QUrl(u"https://secret.example"_s), u"@temporary"_s, false, 0, u"tmp"_s);
        m.set(t2, u"title"_s, u"Two"_s);
        m.setCurrent(t2);
        TabModel n;
        n.restore(m.save([](const QString &w) { return w != u"tmp"; }));
        QCOMPARE(n.count(), 3);
        QCOMPARE(n.get(n.current(), u"title"_s).toString(), u"Two"_s);
        QCOMPARE(n.get(n.current(), u"state"_s).toString(), u"unloaded"_s);
    }

    void workspaces()
    {
        Database own(u":memory:"_s);
        QString id;
        {
            Workspaces w(&own);
            QCOMPARE(w.rowCount(), 5);
            QVERIFY(w.get(u"temporary"_s).value(u"ephemeral"_s).toBool());
            id = w.create(u"Work"_s, u"star"_s, u"#ffffff"_s, u"work"_s);
            QVERIFY(w.set(id, u"shield"_s, u"strict"_s));
            QVERIFY(!w.set(id, u"name"_s, u" "_s));
        }
        Workspaces w(&own);
        QCOMPARE(w.get(id).value(u"shield"_s).toString(), u"strict"_s);
        QCOMPARE(w.findByName(u"work"_s), id);
        while (w.rowCount() > 1)
            QVERIFY(w.remove(w.idAt(0)));
        QVERIFY(!w.remove(w.idAt(0)));
    }

    void historyAndSuggestions()
    {
        Library l(&db, &settings);
        for (int i = 0; i < 3; ++i)
            l.visit(QUrl(u"https://www.kde.org/"_s), u"KDE"_s);
        l.visit(QUrl(u"https://example.com/kde"_s), u"100%_Other"_s);
        l.visit(QUrl(u"https://me:secret@example.com/login"_s), u"Login"_s);
        l.visit(QUrl(u"data:text/html,x"_s), u"No"_s);
        QCOMPARE(l.history({}, 10).size(), 3);
        QVERIFY(l.history(u"secret"_s, 10).isEmpty());
        QCOMPARE(l.history(u"100%_"_s, 10).size(), 1); // no wildcards
        QCOMPARE(l.suggest(u"kde"_s, {}).first().toMap()[u"url"_s].toString(), u"https://www.kde.org/"_s);
        l.addBookmark(QUrl(u"https://bugs.kde.org/"_s), u"Bugs"_s, u"a"_s);
        QCOMPARE(l.suggest(u"kde"_s, u"a"_s).first().toMap()[u"kind"_s].toString(), u"bookmark"_s);
        QCOMPARE(l.topSites(1).first().toMap()[u"host"_s].toString(), u"www.kde.org"_s);
        l.clearHistory(1);
        QVERIFY(l.history({}, 10).isEmpty());
        settings.set(u"saveHistory"_s, false);
        l.visit(QUrl(u"https://a.example"_s), {});
        QVERIFY(l.history({}, 10).isEmpty());
        settings.reset(u"saveHistory"_s);
    }

    void bookmarkFiles()
    {
        QTemporaryDir dir;
        Database d(u":memory:"_s);
        Library l(&d, &settings);
        l.addBookmark(QUrl(u"https://a.example/?x=1&y=2"_s), u"A <b> & c"_s, u"w"_s);
        l.addBookmark(QUrl(u"https://a.example/?x=1&y=2"_s), u"again"_s, u"w"_s);
        const QUrl file = QUrl::fromLocalFile(dir.filePath(u"b.html"_s));
        QCOMPARE(l.exportBookmarks(file), 1);
        QCOMPARE(l.importBookmarks(file, u"w"_s), 0);
        QCOMPARE(l.importBookmarks(file, u"v"_s), 1);
        const QVariantMap b = l.bookmarks(u"v"_s).first().toMap();
        QCOMPARE(b[u"title"_s].toString(), u"A <b> & c"_s);
        QCOMPARE(b[u"url"_s].toString(), u"https://a.example/?x=1&y=2"_s);
        QCOMPARE(l.importBookmarks(QUrl(u"file:///no/file"_s), u"v"_s), -1);
    }

    void readingList()
    {
        Database db(u":memory:"_s);
        Settings settings(&db);
        Library lib(&db, &settings);
        lib.addReading(QUrl(u"https://a.test/x"_s), u"A"_s);
        lib.addReading(QUrl(u"https://user:pw@b.test/"_s), {});
        lib.addReading(QUrl(u"aether://settings"_s), u"no"_s);
        QCOMPARE(lib.reading().size(), 2);
        QVERIFY(lib.isInReading(QUrl(u"https://a.test/x"_s)));
        for (const QVariant &r : lib.reading())
            QVERIFY(!r.toMap().value(u"url"_s).toString().contains(u"pw"));
        lib.setReadingDone(u"https://a.test/x"_s, true);
        QCOMPARE(lib.reading().last().toMap().value(u"title"_s).toString(), u"A"_s); // read ones go last
        lib.removeReading(u"https://a.test/x"_s);
        QCOMPARE(lib.reading().size(), 1);
    }

    void suggestionsKeepSecrets()
    {
        for (const char *yes : {"weather berlin", "qt", "how old is the moon"})
            QVERIFY2(Suggestions::mayAsk(QString::fromLatin1(yes)), yes);
        for (const char *no : {"a", "example.com", "https://x", "me@home", "/etc/passwd", "4111111111111111", "ghp_abcdefghijklmnopqrstuvwxyz0123"})
            QVERIFY2(!Suggestions::mayAsk(QString::fromLatin1(no)), no);
        QCOMPARE(Suggestions::parse("[\"q\",[\"one\",\"\",\"two\"],[]]"), QStringList({u"one"_s, u"two"_s}));
        QVERIFY(Suggestions::parse("<html>").isEmpty());
        Database db(u":memory:"_s);
        Settings settings(&db);
        QVERIFY(!settings.flag(u"searchSuggestions"_s)); // nothing is sent before the user agrees
    }

    void zoom()
    {
        Library l(&db, &settings);
        l.setZoom(QUrl(u"https://a.example/x"_s), 1.5);
        QCOMPARE(l.zoomFor(QUrl(u"https://a.example/y"_s)), 1.5);
        QCOMPARE(l.zoomFor(QUrl(u"https://b.example/"_s)), 1.0);
    }

    void tabGroups()
    {
        TabModel m;
        m.setWorkspace(u"a"_s);
        QList<int> t;
        for (int i = 0; i < 5; ++i)
            t.append(m.add(QUrl(u"https://%1.example"_s.arg(i)), u"default"_s));
        m.setGroup(t[0], u"Work"_s);
        m.setGroup(t[3], u"Work"_s);
        QCOMPARE(m.idsIn(u"a"_s), (QList{t[0], t[3], t[1], t[2], t[4]})); // members stay together
        const int child = m.add(QUrl(u"https://c.example"_s), u"default"_s, false, t[3]);
        QCOMPARE(m.get(child, u"group"_s).toString(), u"Work"_s);
        m.move(t[4], 1);
        m.settleGroup(t[4]);
        QCOMPARE(m.get(t[4], u"group"_s).toString(), u"Work"_s); // dropped in the middle
        m.setGroup(t[0], QString());
        QCOMPARE(m.idsIn(u"a"_s).indexOf(t[0]), 3); // behind the group it left
        m.foldGroup(u"Work"_s, true);
        const QJsonObject saved = m.save([](const QString &) { return true; });
        TabModel n;
        n.restore(saved);
        QCOMPARE(n.groups(), QStringList{u"Work"_s});
        QCOMPARE(n.foldedGroups(), QStringList{u"a/Work"_s});
        n.renameGroup(u"Work"_s, u"Play"_s);
        QCOMPARE(n.groups(), QStringList{u"Play"_s});
        n.closeGroup(u"Play"_s);
        QCOMPARE(n.count(), 3);
    }

    void importsFromOtherBrowsers()
    {
        QTemporaryDir home;
        const QString chrome = home.filePath(u".config/BraveSoftware/Brave-Browser/Default"_s), fox = home.filePath(u".mozilla/firefox/ab.default"_s);
        QDir().mkpath(chrome);
        QDir().mkpath(fox);
        QFile marks(chrome + u"/Bookmarks");
        QVERIFY(marks.open(QIODevice::WriteOnly));
        marks.write("{\"roots\":{\"bookmark_bar\":{\"type\":\"folder\",\"children\":[{\"type\":\"url\",\"name\":\"One\",\"url\":\"https://one.example/\"},{\"type\":\"url\",\"name\":\"Bad\",\"url\":\"javascript:alert(1)\"}]}}}");
        marks.close();
        const auto make = [](const QString &file, const QStringList &sql) {
            {
                QSqlDatabase d = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"make"_s);
                d.setDatabaseName(file);
                QVERIFY(d.open());
                for (const QString &s : sql)
                    QVERIFY2(QSqlQuery(d).exec(s), qPrintable(s));
            }
            QSqlDatabase::removeDatabase(u"make"_s);
        };
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        make(chrome + u"/History", {u"CREATE TABLE urls(url, title, visit_count, last_visit_time, hidden)"_s,
             u"INSERT INTO urls VALUES('https://seen.example/','Seen',4,%1,0)"_s.arg((now + 11644473600000) * 1000)});
        make(fox + u"/places.sqlite", {u"CREATE TABLE moz_places(id, url, title, visit_count, last_visit_date, hidden)"_s,
             u"CREATE TABLE moz_bookmarks(type, fk, title)"_s, u"INSERT INTO moz_places VALUES(1,'https://fox.example/','Fox',2,%1,0)"_s.arg(now * 1000),
             u"INSERT INTO moz_bookmarks VALUES(1,1,NULL)"_s});
        Database db(u":memory:"_s);
        Settings s(&db);
        Library lib(&db, &s);
        Importer importer(&lib, home.path());
        const QVariantList found = importer.sources();
        QCOMPARE(found.size(), 2);
        const QVariantMap a = importer.run(found[0].toMap()[u"id"_s].toString(), u"w"_s, true, true);
        QCOMPARE(a[u"bookmarks"_s].toInt(), 1);
        QCOMPARE(a[u"history"_s].toInt(), 1);
        const QVariantMap b = importer.run(found[1].toMap()[u"id"_s].toString(), u"w"_s, true, true);
        QCOMPARE(b[u"bookmarks"_s].toInt(), 1);
        QCOMPARE(b[u"history"_s].toInt(), 1);
        QCOMPARE(lib.history(u"seen"_s, 5).size(), 1);
        QVERIFY(importer.run(u"/etc"_s, u"w"_s, true, true).contains(u"error"_s));
    }

    // Made-up secrets, sealed the way Chromium does it.
    void importsPasswordsAndCookies()
    {
        QTemporaryDir home;
        const QString brave = home.filePath(u".config/BraveSoftware/Brave-Browser/Default"_s), zen = home.filePath(u".zen/cd.main"_s);
        QDir().mkpath(brave + u"/Network"_s);
        QDir().mkpath(zen);
        QFile(brave + u"/History").open(QIODevice::WriteOnly);
        QFile(zen + u"/places.sqlite").open(QIODevice::WriteOnly);
        const auto make = [](const QString &file, const QStringList &sql) {
            {
                QSqlDatabase d = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"make"_s);
                d.setDatabaseName(file);
                QVERIFY(d.open());
                for (const QString &s : sql)
                    QVERIFY2(QSqlQuery(d).exec(s), qPrintable(s));
            }
            QSqlDatabase::removeDatabase(u"make"_s);
        };
        make(brave + u"/Login Data", {u"CREATE TABLE logins(origin_url, username_value, password_value, blacklisted_by_user)"_s,
             u"INSERT INTO logins VALUES('https://shop.example/login?x=1','me',X'763130bce32f290f6cd5928d15bb660acba7f3',0)"_s,
             u"INSERT INTO logins VALUES('https://bank.example/','me',X'7631310d698b10b2b4a79e3ed8cb40d0524b34',0)"_s,
             u"INSERT INTO logins VALUES('https://lost.example/','me',X'763131019e56de5b692e67fc420f442e480ae5',0)"_s, // another key
             u"INSERT INTO logins VALUES('https://never.example/','','',1)"_s});
        const qint64 later = QDateTime::currentMSecsSinceEpoch() + 86400000;
        make(brave + u"/Network/Cookies", {u"CREATE TABLE cookies(host_key, name, value, encrypted_value, path, expires_utc, is_secure, is_httponly, samesite)"_s,
             u"INSERT INTO cookies VALUES('.shop.example','sid','',X'763131ab2f6a59431800ca59d05b86a7cb40340d930f49b1a700a0a1bc6ca3ab5981bb6cc7e1690e6c180f42f4d673b1379583','/',%1,1,1,1)"_s.arg((later + 11644473600000) * 1000)});
        bool ok = false;
        QCOMPARE(Importer::unlock(QByteArray::fromHex("7631310d698b10b2b4a79e3ed8cb40d0524b34"), "deskword", &ok), QByteArray("pässword"));
        QVERIFY(ok);
        QVERIFY(Importer::unlock(QByteArray::fromHex("763131ab2f6a59431800ca59d05b86a7cb40340d930f49b1a700a0a1bc6ca3ab5981bb6cc7e1690e6c180f42f4d673b1379583"), "deskword", &ok).endsWith("token"));

        Database db(u":memory:"_s);
        Settings s(&db);
        Library lib(&db, &s);
        Vault vault;
        vault.keepInMemory();
        QJSEngine engine;
        const auto read = [&](const QString &origin) {
            engine.evaluate(u"var got=null"_s);
            vault.password(origin, u"me"_s, engine.evaluate(u"(t=>{got=t})"_s));
            return QTest::qWaitFor([&] { return !engine.evaluate(u"got"_s).isNull(); }, 3000) ? engine.evaluate(u"got"_s).toString() : u"-"_s;
        };
        engine.newQObject(&vault);
        QQmlEngine::setObjectOwnership(&vault, QQmlEngine::CppOwnership);
        vault.save(u"https://shop.example"_s, u"me"_s, u"my own"_s, engine.evaluate(u"(()=>{})"_s));
        Importer importer(&lib, home.path());
        importer.connectTo(&vault, nullptr);
        importer.setSecretForTests("deskword");
        engine.newQObject(&importer);
        QQmlEngine::setObjectOwnership(&importer, QQmlEngine::CppOwnership);
        const QVariantList found = importer.sources();
        QCOMPARE(found.size(), 2);
        QVERIFY(found[0].toMap()[u"passwords"_s].toBool() && found[0].toMap()[u"cookies"_s].toBool());
        QVERIFY(!found[1].toMap()[u"passwords"_s].toBool()); // Firefox and its relatives
        engine.evaluate(u"var answer=null"_s);
        importer.take(found[0].toMap()[u"id"_s].toString(), {{u"passwords"_s, true}}, u"w"_s, u"default"_s, engine.evaluate(u"(a=>{answer=a})"_s));
        QTRY_VERIFY(!engine.evaluate(u"answer"_s).isNull());
        const QVariantMap a = engine.evaluate(u"answer"_s).toVariant().toMap();
        QCOMPARE(a[u"passwords"_s].toInt(), 1);
        QCOMPARE(a[u"kept"_s].toInt(), 1);
        QCOMPARE(a[u"unreadable"_s].toInt(), 1);
        QCOMPARE(read(u"https://shop.example"_s), u"my own"_s); // what was here wins
        QCOMPARE(read(u"https://bank.example"_s), u"pässword"_s);
    }

    void readsPasswordFiles()
    {
        bool ok = false;
        auto l = Importer::loginsInCsv(u"name,url,username,password,note\r\nA,https://a.example/x,me,\"p,\"\"q\"\"\nr\",n\r\n,android://z@app/,me,x,\r\n"_s, &ok);
        QVERIFY(ok);
        QCOMPARE(l.size(), 1);
        QCOMPARE(l[0].origin, u"https://a.example"_s);
        QCOMPARE(l[0].password, u"p,\"q\"\nr"_s);
        l = Importer::loginsInCsv(u"\uFEFFfolder,favorite,type,name,notes,fields,reprompt,login_uri,login_username,login_password,login_totp\n,,login,B,,,0,b.example,you,pw,\n"_s, &ok);
        QVERIFY(ok && l.size() == 1);
        QCOMPARE(l[0].origin, u"https://b.example"_s);
        QCOMPARE(l[0].user, u"you"_s);
        QVERIFY(Importer::loginsInCsv(u"a,b\n1,2\n"_s, &ok).isEmpty() && !ok);
    }

    void followsTheDesktop()
    {
        QTemporaryDir home;
        const auto paint = [&](const QString &name, QColor c) {
            QImage i(64, 40, QImage::Format_RGB32);
            i.fill(QColor(20, 22, 30));
            for (int x = 0; x < 24; ++x)
                for (int y = 0; y < 40; ++y)
                    i.setPixelColor(x, y, c);
            QVERIFY(i.save(home.filePath(name)));
        };
        paint(u"red one.png"_s, QColor(210, 40, 50));
        paint(u"green.png"_s, QColor(30, 190, 90));
        const auto note = [&](const QString &file, const QByteArray &text) {
            QDir().mkpath(QFileInfo(home.filePath(file)).path());
            QFile f(home.filePath(file));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
        };
        note(u".local/state/mono-wall/state.json"_s, "{\"recent\":[\"" + home.filePath(u"live.frag"_s).toUtf8() + "\",\"" + home.filePath(u"red one.png"_s).toUtf8() + "\"]}");
        Desktop d(home.path());
        d.refresh();
        QTRY_COMPARE(d.wallpaper(), home.filePath(u"red one.png"_s));
        QVERIFY(d.accent().hsvHue() > 340 || d.accent().hsvHue() < 15);
        QVERIFY(d.accent().value() > 180 && d.darkTone().value() < 25 && d.lightTone().value() > 230);
        // Another program takes over; the change is noticed without asking.
        QTest::qWait(1100);
        note(u".config/hypr/hyprpaper.conf"_s, "preload = ~/green.png\nwallpaper = ,~/green.png\n");
        d.refresh();
        QTRY_COMPARE(d.wallpaper(), home.filePath(u"green.png"_s));
        QTest::qWait(1100);
        note(u".config/hypr/hyprpaper.conf"_s, "wallpaper = ,~/red one.png\n");
        QTRY_COMPARE_WITH_TIMEOUT(d.wallpaper(), home.filePath(u"red one.png"_s), 5000);
        QImage grey(32, 32, QImage::Format_RGB32);
        grey.fill(QColor(90, 90, 90));
        QVERIFY(Desktop::paletteOf(grey).accent.isValid());
    }

    void shortcuts()
    {
        Shortcuts s(&settings);
        for (int i = 0; i < s.rowCount(); ++i)
            for (int j = i + 1; j < s.rowCount(); ++j)
                QVERIFY(s.index(i).data(Shortcuts::SequenceRole).toString().isEmpty()
                        || s.index(i).data(Shortcuts::SequenceRole) != s.index(j).data(Shortcuts::SequenceRole));
        QVERIFY(!s.assign(u"newTab"_s, u"Ctrl+W"_s).isEmpty()); // taken
        QVERIFY(!s.assign(u"newTab"_s, u"A"_s).isEmpty());      // would eat typing
        QVERIFY(s.assign(u"newTab"_s, u"Ctrl+Y"_s).isEmpty());
        QCOMPARE(s.sequence(u"newTab"_s), u"Ctrl+Y"_s);
        QVERIFY(s.assign(u"newTab"_s, u""_s).isEmpty());
        QCOMPARE(s.sequence(u"newTab"_s), QString());
        s.resetAll();
        QCOMPARE(s.sequence(u"newTab"_s), u"Ctrl+T"_s);
        QCOMPARE(s.describe(Qt::Key_Control, Qt::ControlModifier), QString());
        QCOMPARE(s.describe(Qt::Key_K, Qt::ControlModifier | Qt::AltModifier), u"Ctrl+Alt+K"_s);
    }

    void downloadNames()
    {
        QCOMPARE(Downloads::safeName(u"../../.bashrc"_s), u"bashrc"_s);
        QCOMPARE(Downloads::safeName(u"photo\u202Egpj.exe"_s), u"photogpj.exe"_s);
        QCOMPARE(Downloads::safeName(u""_s), u"download"_s);
        QVERIFY(Downloads::safeName(QString(400, u'ä') + u".pdf").toUtf8().size() <= 200);
        QVERIFY(Downloads::isRisky(u"setup.EXE"_s));
        QVERIFY(Downloads::isRisky(u"a.tar.sh"_s));
        QVERIFY(!Downloads::isRisky(u"a.pdf"_s));
        QTemporaryDir dir;
        QFile f(dir.filePath(u"a.tar.gz"_s));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(Downloads::freeName(dir.path(), u"a.tar.gz"_s), u"a (1).tar.gz"_s);
        QCOMPARE(Downloads::freeName(dir.path(), u"b"_s), u"b"_s);
    }

    void profileNames()
    {
        QVERIFY(Profiles::nameProblem(u"work-2"_s).isEmpty());
        for (const QString &bad : {u"../x"_s, u""_s, u"@private"_s, u"A"_s, u"a b"_s, u"."_s})
            QVERIFY(!Profiles::nameProblem(bad).isEmpty());
    }
};

QTEST_MAIN(TestBrowser)
#include "tst_browser.moc"
