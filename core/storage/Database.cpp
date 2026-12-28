// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Database.h"

#include <QDateTime>
#include <QFile>
#include <QLoggingCategory>
#include <QSqlError>
#include <QUuid>

using namespace Qt::StringLiterals;

Q_LOGGING_CATEGORY(lcDb, "aether.storage")

Database::Database(const QString &path)
    : m_path(path), m_connection(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    if (!open()) {
        // A damaged file is kept for rescue, never deleted.
        const QString aside = path + u".damaged-" + QDateTime::currentDateTime().toString(u"yyyyMMdd-HHmmss");
        m_db.close();
        m_db = {};
        QSqlDatabase::removeDatabase(m_connection);
        if (QFile::rename(path, aside)) {
            QFile::remove(path + u"-wal");
            QFile::remove(path + u"-shm");
            m_recoveredFrom = aside;
            qCWarning(lcDb) << "database was damaged and has been moved to" << aside;
        }
        open();
    }
    if (m_db.isOpen())
        migrate();
}

Database::~Database()
{
    m_db.close();
    m_db = {};
    QSqlDatabase::removeDatabase(m_connection);
}

bool Database::open()
{
    m_db = QSqlDatabase::addDatabase(u"QSQLITE"_s, m_connection);
    m_db.setDatabaseName(m_path);
    if (!m_db.open()) {
        qCCritical(lcDb) << "cannot open" << m_path << m_db.lastError().text();
        return false;
    }
    if (m_path != u":memory:")
        QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
    QSqlQuery q(m_db);
    q.exec(u"PRAGMA journal_mode=WAL"_s);
    q.exec(u"PRAGMA synchronous=NORMAL"_s);
    q.exec(u"PRAGMA secure_delete=ON"_s);
    return q.exec(u"PRAGMA quick_check"_s) && q.next() && q.value(0).toString() == u"ok";
}

void Database::migrate()
{
    const int version = scalar(u"PRAGMA user_version"_s).toInt();
    if (version >= kSchemaVersion)
        return;
    // An older version can go back to this copy; the newest one per version stays.
    if (version > 0 && m_path != u":memory:") {
        const QString copy = m_path + u".v%1-backup"_s.arg(version);
        QFile::remove(copy);
        run(u"VACUUM INTO ?"_s, {copy});
        if (!QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner)) {
            qCCritical(lcDb) << "no backup could be made, so the database stays as it is:" << copy;
            return;
        }
    }
    static const char *const first[] = {
        "CREATE TABLE settings(key TEXT PRIMARY KEY, value TEXT NOT NULL)",
        "CREATE TABLE history(url TEXT PRIMARY KEY, title TEXT NOT NULL DEFAULT '', visits INTEGER NOT NULL DEFAULT 1,"
        " last_visit INTEGER NOT NULL)",
        "CREATE INDEX history_time ON history(last_visit DESC)",
        "CREATE TABLE workspaces(id TEXT PRIMARY KEY, name TEXT NOT NULL, icon TEXT NOT NULL, accent TEXT NOT NULL,"
        " profile TEXT NOT NULL, shield TEXT NOT NULL DEFAULT 'default', position INTEGER NOT NULL)",
        "CREATE TABLE bookmarks(id INTEGER PRIMARY KEY, url TEXT NOT NULL, title TEXT NOT NULL,"
        " workspace TEXT NOT NULL, created INTEGER NOT NULL, UNIQUE(url, workspace))",
        "CREATE TABLE session(id INTEGER PRIMARY KEY CHECK(id = 1), data TEXT NOT NULL)",
        "CREATE TABLE site_rules(site TEXT NOT NULL, target TEXT NOT NULL, category TEXT NOT NULL,"
        " action TEXT NOT NULL, PRIMARY KEY(site, target, category))",
        "CREATE TABLE permissions(profile TEXT NOT NULL, origin TEXT NOT NULL, kind TEXT NOT NULL,"
        " state TEXT NOT NULL, PRIMARY KEY(profile, origin, kind))",
        "CREATE TABLE zoom(host TEXT PRIMARY KEY, factor REAL NOT NULL)",
        "CREATE TABLE downloads(id INTEGER PRIMARY KEY, url TEXT NOT NULL, path TEXT NOT NULL, size INTEGER NOT NULL,"
        " state TEXT NOT NULL, finished INTEGER NOT NULL)",
        "CREATE TABLE filter_lists(id TEXT PRIMARY KEY, title TEXT NOT NULL, url TEXT NOT NULL, category TEXT NOT NULL,"
        " enabled INTEGER NOT NULL, builtin INTEGER NOT NULL, updated INTEGER NOT NULL DEFAULT 0,"
        " rules INTEGER NOT NULL DEFAULT 0, error TEXT NOT NULL DEFAULT '')",
        "CREATE TABLE shield_stats(day TEXT NOT NULL, reason TEXT NOT NULL, count INTEGER NOT NULL,"
        " PRIMARY KEY(day, reason))",
    };
    static const char *const second[] = {
        "CREATE TABLE saved_sessions(name TEXT PRIMARY KEY, data TEXT NOT NULL, created INTEGER NOT NULL)",
    };
    static const char *const third[] = {
        "CREATE TABLE reading(url TEXT PRIMARY KEY, title TEXT NOT NULL, added INTEGER NOT NULL, done INTEGER NOT NULL DEFAULT 0)",
    };
    begin();
    if (version < 1)
        for (const char *sql : first)
            run(QString::fromLatin1(sql));
    if (version < 2)
        for (const char *sql : second)
            run(QString::fromLatin1(sql));
    if (version < 3)
        for (const char *sql : third)
            run(QString::fromLatin1(sql));
    run(u"PRAGMA user_version=%1"_s.arg(kSchemaVersion));
    commit();
}

QSqlQuery Database::run(const QString &sql, const QVariantList &args) const
{
    QSqlQuery q(m_db);
    q.prepare(sql);
    for (const QVariant &a : args)
        q.addBindValue(a);
    if (!q.exec())
        qCWarning(lcDb) << q.lastError().text() << "in" << sql;
    return q;
}

QVariant Database::scalar(const QString &sql, const QVariantList &args) const
{
    QSqlQuery q = run(sql, args);
    return q.next() ? q.value(0) : QVariant();
}
