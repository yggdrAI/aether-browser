// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Profiles.h"

#include "../downloads/Downloads.h"
#include "../privacy/FilterEngine.h"
#include "../privacy/Permissions.h"
#include "../privacy/RequestInterceptor.h"
#include "../privacy/Shield.h"
#include "../storage/Settings.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QQuickWebEngineDownloadRequest>
#include <QRegularExpression>
#include <QWebEngineCookieStore>
#include <QWebEngineNotification>

using namespace Qt::StringLiterals;

Profiles::Profiles(Settings *settings, Shield *shield, Downloads *downloads, Permissions *permissions,
                   const QString &dataDir, const QString &cacheDir, QObject *parent)
    : QObject(parent), m_settings(settings), m_shield(shield), m_downloads(downloads), m_permissions(permissions),
      m_dataDir(dataDir), m_cacheDir(cacheDir)
{
    wipeIfAsked();
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key == u"cacheMb" || key == u"compatUserAgent")
            for (QQuickWebEngineProfile *p : std::as_const(m_profiles))
                configure(p);
    });
}

Profiles::~Profiles() { qDeleteAll(m_profiles); }

QString Profiles::nameProblem(const QString &name)
{
    static const QRegularExpression ok(u"^[a-z0-9][a-z0-9_-]{0,31}$"_s);
    return ok.match(name).hasMatch() ? QString() : tr("Use small letters, digits and dashes, at most 32.");
}

QStringList Profiles::names() const
{
    QStringList out = QDir(root()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (auto it = m_profiles.keyBegin(); it != m_profiles.keyEnd(); ++it)
        if (!isEphemeral(*it) && !out.contains(*it))
            out.append(*it);
    out.removeIf([this](const QString &n) {
        return !nameProblem(n).isEmpty() || QFile::exists(root() + u'/' + n + u"/aether-remove");
    });
    out.removeAll(u"default"_s);
    out.sort();
    out.prepend(u"default"_s);
    return out;
}

QQuickWebEngineProfile *Profiles::get(const QString &wanted)
{
    const QString name = isEphemeral(wanted) || nameProblem(wanted).isEmpty() ? wanted : u"default"_s;
    if (QQuickWebEngineProfile *p = m_profiles.value(name))
        return p;

    const bool memoryOnly = isEphemeral(name);
    auto *p = memoryOnly ? new QQuickWebEngineProfile(this) : new QQuickWebEngineProfile(name, this);
    Q_ASSERT(p->isOffTheRecord() == memoryOnly);
    if (!memoryOnly) {
        p->setPersistentCookiesPolicy(QQuickWebEngineProfile::AllowPersistentCookies);
        QDir().mkpath(root() + u'/' + name);
    }
    // The Permissions class is the only memory for permissions.
    p->setPersistentPermissionsPolicy(QQuickWebEngineProfile::PersistentPermissionsPolicy::AskEveryTime);
    configure(p);
    p->setUrlRequestInterceptor(new RequestInterceptor(m_shield, m_settings, memoryOnly, p));

    QWebEngineCookieStore *store = p->cookieStore();
    store->setCookieFilter([shield = m_shield](const QWebEngineCookieStore::FilterRequest &r) {
        return shield->acceptCookie(r.firstPartyUrl, r.origin, r.thirdParty);
    });
    connect(store, &QWebEngineCookieStore::cookieAdded, this, [this, name](const QNetworkCookie &c) {
        QList<QNetworkCookie> &list = m_cookies[name];
        list.removeIf([&](const QNetworkCookie &o) { return o.hasSameIdentifier(c); });
        list.append(c);
        Q_EMIT cookiesChanged();
    });
    connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this, name](const QNetworkCookie &c) {
        m_cookies[name].removeIf([&](const QNetworkCookie &o) { return o.hasSameIdentifier(c); });
        Q_EMIT cookiesChanged();
    });
    store->loadAllCookies();

    connect(p, &QQuickWebEngineProfile::downloadRequested, this, [this, memoryOnly](QQuickWebEngineDownloadRequest *d) {
        m_downloads->start(d, d->property("view").value<QObject *>(), memoryOnly);
    });
    connect(p, &QQuickWebEngineProfile::presentNotification, this, &Profiles::notificationRequested);
    m_profiles.insert(name, p);
    if (!memoryOnly)
        Q_EMIT changed();
    return p;
}

void Profiles::configure(QQuickWebEngineProfile *p)
{
    if (m_userAgent.isEmpty())
        m_userAgent = p->httpUserAgent();
    // Looking like plain Chromium avoids "unsupported browser" pages and makes
    // this browser less distinctive.
    static const QRegularExpression token(u" ?QtWebEngine/[^ ]+"_s);
    p->setHttpUserAgent(m_settings->flag(u"compatUserAgent"_s) ? QString(m_userAgent).remove(token) : m_userAgent);
    p->setHttpCacheMaximumSize(qBound(0, m_settings->get<int>(u"cacheMb"_s), 2000) * 1024 * 1024);
}

QString Profiles::create(const QString &name)
{
    if (const QString problem = nameProblem(name); !problem.isEmpty())
        return problem;
    if (names().contains(name))
        return tr("There is already a profile with that name.");
    QFile::remove(root() + u'/' + name + u"/aether-remove");
    get(name);
    return {};
}

void Profiles::remove(const QString &name)
{
    if (name == u"default" || isEphemeral(name) || !nameProblem(name).isEmpty())
        return;
    QFile f(root() + u'/' + name + u"/aether-remove");
    if (f.open(QIODevice::WriteOnly))
        f.close();
    if (QQuickWebEngineProfile *p = m_profiles.value(name))
        p->cookieStore()->deleteAllCookies();
    m_permissions->forgetProfile(name);
    Q_EMIT changed();
}

void Profiles::end(const QString &name)
{
    if (!isEphemeral(name))
        return;
    if (QQuickWebEngineProfile *p = m_profiles.take(name))
        p->deleteLater();
    m_cookies.remove(name);
    m_permissions->forgetProfile(name);
}

void Profiles::clearCookies()
{
    // Also those of profiles that were not used since the start.
    for (const QString &n : names())
        get(n);
    for (QQuickWebEngineProfile *p : std::as_const(m_profiles))
        p->cookieStore()->deleteAllCookies();
}

void Profiles::clearCache()
{
    for (const QString &n : names())
        get(n);
    for (QQuickWebEngineProfile *p : std::as_const(m_profiles))
        p->clearHttpCache();
}

static bool belongsTo(const QNetworkCookie &c, const QString &site)
{
    const QString d = c.domain().startsWith(u'.') ? c.domain().mid(1) : c.domain();
    return d == site || d.endsWith(u'.' + site);
}

void Profiles::clearSiteCookies(const QString &profile, const QString &site)
{
    QQuickWebEngineProfile *p = m_profiles.value(profile);
    if (!p || site.isEmpty())
        return;
    const QList<QNetworkCookie> all = m_cookies.value(profile);
    for (const QNetworkCookie &c : all)
        if (belongsTo(c, site))
            p->cookieStore()->deleteCookie(c);
}

int Profiles::siteCookieCount(const QString &profile, const QString &site) const
{
    const QList<QNetworkCookie> all = m_cookies.value(profile);
    return int(std::count_if(all.begin(), all.end(), [&](const QNetworkCookie &c) { return belongsTo(c, site); }));
}

void Profiles::clearSiteDataAtNextStart()
{
    QFile f(m_dataDir + u"/wipe-site-data");
    if (f.open(QIODevice::WriteOnly))
        f.close();
    Q_EMIT changed();
}

bool Profiles::wipePending() const { return QFile::exists(m_dataDir + u"/wipe-site-data"); }

void Profiles::wipeIfAsked()
{
    const bool everything = wipePending();
    for (const QString &n : QDir(root()).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        if (!nameProblem(n).isEmpty())
            continue;
        const bool gone = QFile::exists(root() + u'/' + n + u"/aether-remove");
        if (!everything && !gone)
            continue;
        QDir(root() + u'/' + n).removeRecursively();
        QDir(cacheRoot() + u'/' + n).removeRecursively();
        if (!gone)
            QDir().mkpath(root() + u'/' + n);
    }
    QFile::remove(m_dataDir + u"/wipe-site-data");
}

double Profiles::cacheSize() const
{
    double sum = 0;
    for (QDirIterator it(cacheRoot(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();)
        sum += double(it.nextFileInfo().size());
    return sum;
}

int Profiles::purgeCookies(const std::function<bool(const QString &)> &unwanted)
{
    int n = 0;
    QHash<QString, bool> known;
    for (auto it = m_cookies.cbegin(); it != m_cookies.cend(); ++it) {
        QQuickWebEngineProfile *p = m_profiles.value(it.key());
        const QList<QNetworkCookie> cookies = it.value(); // deleting changes the original
        for (const QNetworkCookie &c : cookies) {
            const QString host = c.domain().startsWith(u'.') ? c.domain().sliced(1) : c.domain();
            const QString domain = FilterEngine::registrableDomain(host);
            if (p && !domain.isEmpty() && (known.contains(domain) ? known[domain] : known[domain] = unwanted(domain))) {
                p->cookieStore()->deleteCookie(c);
                ++n;
            }
        }
    }
    return n;
}
