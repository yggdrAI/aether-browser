// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QVariantList>

// Owns the SQLite connection that holds all persistent browser data and brings
// its schema up to date. Used from the UI thread only.
class Database
{
public:
    explicit Database(const QString &path); // ":memory:" for tests
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool isOpen() const { return m_db.isOpen(); }
    QString path() const { return m_path; }
    // Set when a damaged file was moved aside and a new one started.
    QString recoveredFrom() const { return m_recoveredFrom; }

    // Runs one statement with positional parameters; failures are logged.
    QSqlQuery run(const QString &sql, const QVariantList &args = {}) const;
    QVariant scalar(const QString &sql, const QVariantList &args = {}) const;

    bool begin() { return m_db.transaction(); }
    bool commit() { return m_db.commit(); }

    static constexpr int kSchemaVersion = 2;

private:
    bool open();
    void migrate();

    QString m_path;
    QString m_connection;
    QString m_recoveredFrom;
    QSqlDatabase m_db;
};
