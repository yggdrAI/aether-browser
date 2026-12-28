// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariantList>

class Database;
class Settings;

// What sites may use: camera, microphone, location, notifications and so on.
// This is the only record of permissions; Chromium is told to remember none.
class Permissions : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
public:
    Permissions(Database *db, Settings *settings, QObject *parent = nullptr);
    int revision() const { return m_revision; }

    // Kinds asked for by one request of QWebEnginePermission::PermissionType.
    Q_INVOKABLE static QStringList kindsOf(int permissionType);
    Q_INVOKABLE static QString label(const QString &kind);
    // allow | block | ask, for all kinds together: one block blocks the lot.
    Q_INVOKABLE QString decide(const QString &profile, const QUrl &origin, const QStringList &kinds) const;
    // Private profiles are remembered in memory only.
    Q_INVOKABLE void remember(const QString &profile, const QUrl &origin, const QStringList &kinds, bool allow);
    Q_INVOKABLE void forget(const QString &profile, const QString &origin, const QString &kind);
    Q_INVOKABLE void forgetSite(const QUrl &url);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QVariantList list() const;
    Q_INVOKABLE QVariantList forSite(const QString &profile, const QUrl &url) const;
    void forgetProfile(const QString &profile);

Q_SIGNALS:
    void changed();

private:
    static QString originOf(const QUrl &url);
    void bump() { ++m_revision; Q_EMIT changed(); }
    Database *m_db;
    Settings *m_settings;
    QHash<QString, bool> m_memory; // "profile|origin|kind"
    int m_revision = 0;
};
