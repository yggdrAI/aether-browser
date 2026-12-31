// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QDate>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QReadWriteLock>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

class Database;
class FilterLists;
class Settings;
class SiteRules;

// AETHER Shield: decides about every request a page makes and keeps count.
//
// What it can and cannot see: it sees every request that goes to the network,
// so it can stop any script file. Script written into the page itself never
// appears here; only the per-site JavaScript switch covers that, all or
// nothing.
class Shield : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY activity)
    Q_PROPERTY(QVariantMap totals READ totals NOTIFY activity)
    Q_PROPERTY(QVariantMap session READ session NOTIFY activity)
public:
    enum Reason { Allowed, Ad, Tracker, Social, Custom, Script, Rule, Popup, Redirect, Malware, ReasonCount };

    struct Request {
        QUrl url;
        QUrl page;          // the top-level page
        QString category;   // see SiteRules
        QByteArray type;    // resource type in filter-list terms
        QByteArray method = "GET";
        bool isPrivate = false;
    };
    struct Verdict {
        bool block = false;
        Reason reason = Allowed;
    };

    Shield(Database *db, Settings *settings, SiteRules *rules, FilterLists *lists, QObject *parent = nullptr);
    ~Shield() override;

    // The decision alone, without counting anything.
    Verdict decide(const Request &request) const;
    // Decides and counts; called for every request.
    bool shouldBlock(const Request &request);

    // off | standard | strict, after site rule, workspace and global setting.
    Q_INVOKABLE QString levelFor(const QUrl &page) const;
    Q_INVOKABLE static QString siteOf(const QUrl &page);

    // To be called when a page is about to load in a tab. The workspace level
    // applies to the site until it is opened from another workspace.
    Q_INVOKABLE void beginPage(const QUrl &page, bool isPrivate, const QString &workspaceLevel);
    Q_INVOKABLE bool javaScriptAllowed(const QUrl &page) const;
    // Known advertising target of a popup or an unrequested redirect?
    Q_INVOKABLE bool isUnwantedNavigation(const QUrl &target, const QUrl &from, bool popup) const;
    Q_INVOKABLE void countNavigation(const QUrl &target, const QUrl &from, bool popup, bool isPrivate);

    // Script that hides ad elements on a page; empty if there is nothing to do.
    Q_INVOKABLE QString cosmeticScript(const QUrl &page) const;
    // For the page's own world, before anything else runs there.
    Q_INVOKABLE QString pageScript(const QUrl &page) const;
    Q_INVOKABLE QString fingerprintScript() const; // the same for all pages
    // Known for malware or fraud, and the user did not insist.
    Q_INVOKABLE bool isDangerous(const QUrl &url) const;
    Q_INVOKABLE void allowDangerous(const QUrl &url) { m_dangerAllowed.insert(url.host()); }
    // The address without tracking parameters; empty if there are none.
    QUrl cleaned(const QUrl &url) const;
    bool isTracker(const QString &domain) const;
    Q_INVOKABLE static QString collectorScript();
    Q_INVOKABLE QString genericScript(const QUrl &page, const QVariantMap &found) const;

    // {level, blocked, ads, trackers, social, scripts, domains:[...]}
    Q_INVOKABLE QVariantMap report(const QUrl &page, bool isPrivate) const;
    Q_INVOKABLE QVariantList scriptsOn(const QUrl &page, bool isPrivate) const; // [{url, host, name, blocked}]
    Q_INVOKABLE int blockedOn(const QUrl &page, bool isPrivate) const;
    // Newest first: {serial, time, site, host, url, category, reason, blocked}
    Q_INVOKABLE QVariantList log(const QString &filter, int limit) const;
    Q_INVOKABLE QVariantList topBlocked(int limit) const;
    Q_INVOKABLE QVariantList daily(int days) const; // [{day, count}]
    Q_INVOKABLE void clearLog();
    Q_INVOKABLE void resetStatistics();
    void forgetPrivate();

    // HTTPS-first: the address to use instead, or empty to leave it.
    QUrl upgrade(const QUrl &url);
    Q_INVOKABLE bool wasUpgraded(const QUrl &url) const { return m_upgraded.contains(url.host()); }
    Q_INVOKABLE void allowHttp(const QString &host) { m_httpAllowed.insert(host); m_upgraded.remove(host); }

    // Cookie decision. May be called from any thread.
    bool acceptCookie(const QUrl &page, const QUrl &origin, bool thirdParty) const;

    int revision() const { return m_revision; }
    QVariantMap totals() const;
    QVariantMap session() const;
    void flush();

    static QString reasonName(Reason reason);

Q_SIGNALS:
    void activity();       // at most a few times per second
    void configChanged();  // level or rules changed

private:
    struct Domain {
        QString host;
        bool thirdParty = false;
        QMap<QString, QPair<int, int>> categories; // category -> allowed, blocked
    };
    struct Page {
        int counts[ReasonCount] = {};
        QHash<QString, Domain> domains;
        QMap<QString, bool> scripts; // address without query -> blocked
    };
    struct Entry {
        qint64 serial;
        qint64 time;
        QString site, host, url, category;
        Reason reason;
        bool blocked;
    };
    static QString pageKey(const QString &site, bool isPrivate) { return isPrivate ? u'!' + site : site; }
    void count(const QString &site, const QUrl &url, const QString &category, const Verdict &verdict, bool isPrivate);
    void refreshCookiePolicy();
    static QString hideScript(const QStringList &selectors, const QStringList &styles = {});

    Database *m_db;
    Settings *m_settings;
    SiteRules *m_rules;
    FilterLists *m_lists;
    QHash<QString, Page> m_pages;
    QHash<QString, QString> m_workspaceLevels; // site -> level
    QList<Entry> m_log;                        // ring, newest last
    QHash<QString, int> m_blockedHosts;
    qint64 m_session[ReasonCount] = {}, m_unsaved[ReasonCount] = {};
    QMap<QString, qint64> m_stored;
    QSet<QString> m_httpAllowed, m_upgraded, m_dangerAllowed;
    QTimer m_notify, m_save;
    int m_revision = 0;
    qint64 m_serial = 0; // of the last log entry
    mutable QHash<QString, qint64> m_daily;    // what is stored per day, kept for daily()
    mutable std::pair<QDate, int> m_dailyFor;  // the day and span it was read for

    struct CookiePolicy {
        bool blockThirdParty = true;
        QHash<QString, bool> sites; // site -> accept
        QSet<QString> relaxed;      // shield switched off
        QString global;
    };
    mutable QReadWriteLock m_cookieLock;
    CookiePolicy m_cookies;
};
