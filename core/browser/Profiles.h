// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <QHash>
#include <QNetworkCookie>
#include <QObject>
#include <QQuickWebEngineProfile>
#include <QStringList>

class Downloads;
class Permissions;
class Settings;
class Shield;
class QWebEngineNotification;

// Browser profiles. Each has its own cookies, storage and cache, which is the
// real isolation boundary between browsing contexts. Names starting with '@'
// live in memory only and leave nothing behind.
class Profiles : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
public:
    Profiles(Settings *settings, Shield *shield, Downloads *downloads, Permissions *permissions,
             const QString &dataDir, const QString &cacheDir, QObject *parent = nullptr);
    ~Profiles() override;

    QStringList names() const; // those stored on disk
    Q_INVOKABLE QQuickWebEngineProfile *get(const QString &name);
    Q_INVOKABLE static bool isEphemeral(const QString &name) { return name.startsWith(u'@'); }
    // Returns an error text, or an empty string.
    Q_INVOKABLE QString create(const QString &name);
    Q_INVOKABLE void remove(const QString &name); // data goes at the next start
    // Ends an in-memory profile and with it everything it holds. No view may
    // use it any more.
    void end(const QString &name);

    Q_INVOKABLE void clearCookies();
    int addCookies(const QString &profile, const QList<QNetworkCookie> &cookies); // those still valid
    Q_INVOKABLE void clearCache();
    Q_INVOKABLE void clearSiteCookies(const QString &profile, const QString &site);
    Q_INVOKABLE int siteCookieCount(const QString &profile, const QString &site) const;
    // Local storage, databases and service workers can only be removed while
    // Chromium is not running, so this happens at the next start.
    Q_INVOKABLE void clearSiteDataAtNextStart();
    Q_INVOKABLE bool wipePending() const;
    Q_INVOKABLE double cacheSize() const; // bytes on disk

    static QString nameProblem(const QString &name);
    QString userAgent() const { return m_userAgent; }

    // Deletes cookies of domains the function names; returns how many.
    int purgeCookies(const std::function<bool(const QString &domain)> &unwanted);

Q_SIGNALS:
    void changed();
    void notificationRequested(QWebEngineNotification *notification);
    void cookiesChanged();

private:
    void configure(QQuickWebEngineProfile *profile);
    void wipeIfAsked();
    QString root() const { return m_dataDir + u"/QtWebEngine"; }
    QString cacheRoot() const { return m_cacheDir + u"/QtWebEngine"; }
    Settings *m_settings;
    Shield *m_shield;
    Downloads *m_downloads;
    Permissions *m_permissions;
    QString m_dataDir, m_cacheDir, m_userAgent;
    QHash<QString, QQuickWebEngineProfile *> m_profiles;
    QHash<QString, QList<QNetworkCookie>> m_cookies;
};
