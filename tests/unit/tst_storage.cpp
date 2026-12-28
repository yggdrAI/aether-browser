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
