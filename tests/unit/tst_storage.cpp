// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "storage/Database.h"
#include "storage/Settings.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestStorage : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void settingsTravel()
    {
        QTemporaryDir dir;
        const QUrl file = QUrl::fromLocalFile(dir.filePath(u"set.json"_s));
        {
            Database db(dir.filePath(u"a.sqlite"_s));
            Settings s(&db);
            s.set(u"tabWidth"_s, 180);
            s.set(u"glassBlur"_s, 0.25);
            s.set(u"userName"_s, u"Somebody"_s);
            QVERIFY(s.saveTo(file));
        }
        QFile f(file.toLocalFile());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(!f.readAll().contains("Somebody"));
        Database db(dir.filePath(u"b.sqlite"_s));
        Settings s(&db);
        s.set(u"userName"_s, u"Other"_s);
        s.set(u"density"_s, u"roomy"_s);
        QCOMPARE(s.loadFrom(file), 2);
        QCOMPARE(s.get<int>(u"tabWidth"_s), 180);
        QCOMPARE(s.value(u"glassBlur"_s).toDouble(), 0.25);
        QCOMPARE(s.text(u"density"_s), u"normal"_s); // not in the file: the default
        QCOMPARE(s.text(u"userName"_s), u"Other"_s); // not touched
        const auto load = [&](const QByteArray &text) {
            QFile bad(dir.filePath(u"bad.json"_s));
            return bad.open(QIODevice::WriteOnly) && bad.write(text) >= 0 && (bad.close(), true) ? s.loadFrom(QUrl::fromLocalFile(bad.fileName())) : -2;
        };
        QCOMPARE(load("nonsense"), -1);
        QCOMPARE(load("{\"aetherSettings\":{\"tabWidth\":{\"a\":1},\"noSuchKey\":3}}"), 0); // wrong kind of value
        QCOMPARE(s.get<int>(u"tabWidth"_s), 230);
    }

    void settingsPersist()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"a.sqlite"_s);
        {
            Database db(path);
            Settings s(&db);
            QCOMPARE(s.text(u"theme"_s), u"dark"_s);
            QSignalSpy spy(&s, &Settings::changed);
            s.set(u"theme"_s, u"light"_s);
            s.set(u"suspendMinutes"_s, 12.0); // QML numbers are doubles
            s.set(u"shortcuts"_s, QVariantMap{{u"newTab"_s, u"Ctrl+Y"_s}});
            QCOMPARE(spy.count(), 3);
            s.set(u"theme"_s, u"light"_s);
            QCOMPARE(spy.count(), 3);
        }
        Database db(path);
        Settings s(&db);
        QCOMPARE(s.text(u"theme"_s), u"light"_s);
        QCOMPARE(s.get<int>(u"suspendMinutes"_s), 12);
        QCOMPARE(s.value(u"shortcuts"_s).toMap().value(u"newTab"_s).toString(), u"Ctrl+Y"_s);
        s.reset(u"theme"_s);
        QCOMPARE(s.text(u"theme"_s), u"dark"_s);
        QCOMPARE(db.scalar(u"SELECT count(*) FROM settings WHERE key='theme'"_s).toInt(), 0);
    }

    void unknownAndWrongValuesAreRejected()
    {
        Database db(u":memory:"_s);
        Settings s(&db);
        QTest::ignoreMessage(QtWarningMsg, "unknown setting nonsense");
        s.set(u"nonsense"_s, 1);
        QVERIFY(!s.contains(u"nonsense"_s));
        s.set(u"suspendMinutes"_s, u"abc"_s);
        QCOMPARE(s.get<int>(u"suspendMinutes"_s), 30);
    }

    void filesArePrivate()
    {
        QTemporaryDir dir;
        Database db(dir.filePath(u"a.sqlite"_s));
        const auto others = QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther;
        QVERIFY(!(QFile::permissions(db.path()) & others));
    }

    // The path of someone who has used AETHER since its first version.
    void upgradesKeepDataAndACopy()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"old.db"_s);
        {
            Database db(path);
            db.run(u"INSERT INTO bookmarks(url, title, workspace, created) VALUES('https://a.test/','A','personal',1)"_s);
            db.run(u"DROP TABLE reading"_s);
            db.run(u"DROP TABLE saved_sessions"_s);
            db.run(u"PRAGMA user_version=1"_s);
        }
        {
            Database db(path);
            QCOMPARE(db.scalar(u"PRAGMA user_version"_s).toInt(), Database::kSchemaVersion);
            QCOMPARE(db.scalar(u"SELECT title FROM bookmarks"_s).toString(), u"A"_s);
            QCOMPARE(db.scalar(u"SELECT count(*) FROM reading"_s).toInt(), 0);
            QCOMPARE(db.scalar(u"SELECT count(*) FROM saved_sessions"_s).toInt(), 0);
        }
        const QString copy = path + u".v1-backup";
        QVERIFY(QFile::exists(copy));
        QCOMPARE(QFile::permissions(copy) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        Database old(copy); // opens and still holds everything
        QCOMPARE(old.scalar(u"SELECT title FROM bookmarks"_s).toString(), u"A"_s);
    }

    void damagedFileIsMovedAside()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"a.sqlite"_s);
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(8192, 'x'));
        f.close();
        Database db(path);
        QVERIFY(db.isOpen());
        QVERIFY(!db.recoveredFrom().isEmpty());
        QCOMPARE(QFileInfo(db.recoveredFrom()).size(), 8192);
        Settings s(&db);
        s.set(u"theme"_s, u"light"_s);
        QCOMPARE(db.scalar(u"SELECT count(*) FROM settings"_s).toInt(), 1);
    }
};

QTEST_GUILESS_MAIN(TestStorage)
#include "tst_storage.moc"
