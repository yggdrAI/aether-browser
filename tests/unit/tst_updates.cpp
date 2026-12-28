// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "../integration/WebServer.h"
#include "platform/Updates.h"
#include "storage/Database.h"
#include "storage/Settings.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

// The browser's half against files made by the other half, scripts/release.py.
class TestUpdates : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    QByteArray key, other;
    const QString platform = u"linux-x86_64-arch"_s, package = u"aether-browser-9.0.0-1-x86_64.pkg.tar.zst"_s;

    QByteArray script(const QStringList &args)
    {
        QProcess p;
        p.start(u"python3"_s, QStringList{QStringLiteral(RELEASE_SCRIPT)} + args);
        p.waitForFinished();
        if (p.exitCode())
            qWarning() << p.readAllStandardError();
        return p.readAllStandardOutput().trimmed();
    }
    QByteArray file(const QString &name) { QFile f(dir.filePath(u"out/"_s + name)); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
    void sign(const QString &version, const QString &with = u"key"_s)
    {
        script({u"sign"_s, u"--key"_s, dir.filePath(with), u"--no-source"_s, u"--version"_s, version, u"--notes"_s, u"Better"_s, dir.filePath(u"out"_s)});
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (QStandardPaths::findExecutable(u"openssl"_s).isEmpty() || QStandardPaths::findExecutable(u"python3"_s).isEmpty())
            QSKIP("openssl or python3 is missing");
        key = QByteArray::fromBase64(script({u"keygen"_s, dir.filePath(u"key"_s)}));
        other = QByteArray::fromBase64(script({u"keygen"_s, dir.filePath(u"other"_s)}));
        QCOMPARE(key.size(), 32);
        QVERIFY(QDir(dir.path()).mkdir(u"out"_s));
        QFile f(dir.filePath(u"out/"_s + package));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(QByteArray(300000, 'a')) == 300000);
        f.close();
        sign(u"9.0.0"_s);
    }

    void refusesWhatIsNotRight()
    {
        const QByteArray text = file(u"release.json"_s), sig = file(u"release.json.sig"_s);
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const auto problem = [&](const QByteArray &t, const QByteArray &s, const QByteArray &k, const QDateTime &at, const QDateTime &seen, const QString &on) {
            return Updates::read(t, s, k, on, at, seen).problem;
        };
        QCOMPARE(problem(text, sig, key, now, {}, platform), QString());
        QCOMPARE(Updates::read(text, sig, key, platform, now, {}).version, QVersionNumber(9, 0, 0));
        QVERIFY(!problem(text, sig, other, now, {}, platform).isEmpty());                                // another key
        QVERIFY(!problem(QByteArray(text).replace("9.0.0", "9.0.1"), sig, key, now, {}, platform).isEmpty()); // changed
        QVERIFY(!problem(text, "", key, now, {}, platform).isEmpty());                                    // not signed
        QVERIFY(!problem(text, sig, key, now.addDays(400), {}, platform).isEmpty());                      // kept back for long
        QVERIFY(!problem(text, sig, key, now, now.addDays(1), platform).isEmpty());                       // an older one replayed
        QVERIFY(!problem(text, sig, key, now, {}, u"windows"_s).isEmpty());
    }

    void downloadsOnlyWhatWasSigned()
    {
        WebServer server;
        const auto serve = [&] {
            for (const QString &n : {u"release.json"_s, u"release.json.sig"_s, package})
                server.pages[u'/' + n] = {file(n), "application/octet-stream"};
        };
        Database db(u":memory:"_s);
        Settings settings(&db);
        Updates u(&settings, dir.filePath(u"cache"_s));
        QVERIFY(!u.available()); // nothing built in, nothing asked
        u.configure(QUrl(u"http://example.org/release.json"_s), key, platform);
        QVERIFY(!u.available()); // only over https
        u.configure(QUrl(u"http://127.0.0.1:%1/release.json"_s.arg(server.serverPort())), key, platform);
        serve();
        u.check();
        QTRY_COMPARE(u.state(), Updates::Found);
        QCOMPARE(u.notes(), u"Better"_s);
        server.pages[u'/' + package].body[5] = 'b';
        u.load();
        QTRY_COMPARE(u.state(), Updates::Failed);
        QVERIFY(QDir(dir.filePath(u"cache"_s)).isEmpty()); // no trace of the wrong file
        serve();
        u.check();
        QTRY_COMPARE(u.state(), Updates::Found);
        u.load();
        QTRY_COMPARE(u.state(), Updates::Ready);
        QCOMPARE(QFileInfo(u.file()).size(), 300000);
        sign(u"0.0.1"_s); // rightly signed, but a step back
        serve();
        u.check();
        QTRY_COMPARE(u.state(), Updates::Current);
        sign(u"9.0.0"_s, u"other"_s);
        serve();
        u.check();
        QTRY_COMPARE(u.state(), Updates::Failed);
    }
};

QTEST_GUILESS_MAIN(TestUpdates)
#include "tst_updates.moc"
