// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Shield.h"

#include "../storage/Database.h"
#include "../storage/Settings.h"
#include "FilterLists.h"
#include "Fingerprint.h"
#include "SiteRules.h"

#include <QDateTime>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

namespace {
constexpr int kLogSize = 600;
constexpr int kMaxPages = 200;
}

Shield::Shield(Database *db, Settings *settings, SiteRules *rules, FilterLists *lists, QObject *parent)
    : QObject(parent), m_db(db), m_settings(settings), m_rules(rules), m_lists(lists)
{
    QSqlQuery q = db->run(u"SELECT reason, SUM(count) FROM shield_stats GROUP BY reason"_s);
    while (q.next())
        m_stored[q.value(0).toString()] = q.value(1).toLongLong();

    m_notify.setSingleShot(true);
    m_notify.setInterval(300);
    connect(&m_notify, &QTimer::timeout, this, [this] { ++m_revision; Q_EMIT activity(); });
    m_save.setSingleShot(true);
    m_save.setInterval(5000);
    connect(&m_save, &QTimer::timeout, this, &Shield::flush);

    connect(rules, &SiteRules::changed, this, [this] { refreshCookiePolicy(); Q_EMIT configChanged(); });
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key == u"blockThirdPartyCookies")
            refreshCookiePolicy();
        if (key == u"shieldLevel" || key.endsWith(u"PartyScripts"))
            Q_EMIT configChanged();
    });
    refreshCookiePolicy();
}

Shield::~Shield() { flush(); }

QString Shield::reasonName(Reason reason)
{
    static const QString names[] = {u"allowed"_s, u"ads"_s, u"trackers"_s, u"social"_s, u"custom"_s,
                                    u"scripts"_s, u"rules"_s, u"popups"_s, u"redirects"_s, u"malware"_s};
    return names[reason];
}

QString Shield::siteOf(const QUrl &page)
{
    return FilterEngine::registrableDomain(page.host());
}

QString Shield::levelFor(const QUrl &page) const
{
    const QString site = siteOf(page);
    if (const QString own = m_rules->option(site, u"shield"_s); !own.isEmpty())
        return own;
    if (const auto it = m_workspaceLevels.constFind(site); it != m_workspaceLevels.constEnd())
        return *it;
    return m_settings->text(u"shieldLevel"_s);
}

void Shield::beginPage(const QUrl &page, bool isPrivate, const QString &workspaceLevel)
{
    const QString site = siteOf(page);
    if (site.isEmpty())
        return;
    if (workspaceLevel.isEmpty() || workspaceLevel == u"default")
        m_workspaceLevels.remove(site);
    else
        m_workspaceLevels[site] = workspaceLevel;
    if (m_pages.size() > kMaxPages)
        m_pages.clear();
    m_pages[pageKey(site, isPrivate)] = {};
    m_notify.start();
}

Shield::Verdict Shield::decide(const Request &r) const
{
    const QString site = siteOf(r.page);
    if (site.isEmpty())
        return {};
    const QString level = levelFor(r.page);
    if (level == u"off")
        return {};

    const QString host = r.url.host();
    const QString domain = FilterEngine::registrableDomain(host);
    const bool thirdParty = domain != site;

    // 1. What the user decided always wins.
    if (const auto action = m_rules->resolve(site, host, domain, thirdParty, r.category))
        return *action == u"block" ? Verdict{true, r.category == u"script" ? Script : Rule} : Verdict{};

    // 2. Filter lists. The user's own rules come first and may exempt requests.
    static const std::pair<QString, Reason> order[] = {
        {u"custom"_s, Custom}, {u"malware"_s, Malware}, {u"ads"_s, Ad}, {u"trackers"_s, Tracker}, {u"social"_s, Social}};
    const QByteArray url = r.url.toEncoded(QUrl::RemoveFragment | QUrl::RemoveUserInfo);
    const QByteArray source = r.page.toEncoded(QUrl::RemoveFragment | QUrl::RemoveUserInfo);
    // Gentle keeps what protects and lets go of what may break a page.
    const bool gentle = level == u"gentle";
    for (const auto &[category, reason] : order) {
        if (gentle && (reason == Ad || reason == Social))
            continue;
        const auto engine = m_lists->engines().value(category);
        if (!engine)
            continue;
        const int v = engine->check(url, source, r.type, r.method, reason == Custom);
        if (v & FilterEngine::Block)
            return {true, reason};
        if (reason == Custom && (v & FilterEngine::Exception))
            return {};
    }

    // 3. Default script policy.
    if (r.category == u"script" && !gentle) {
        const QString policy = m_settings->text(thirdParty ? u"thirdPartyScripts"_s : u"firstPartyScripts"_s);
        if (policy == u"block" || (thirdParty && level == u"strict"))
            return {true, Script};
    }
    return {};
}

bool Shield::shouldBlock(const Request &r)
{
    const Verdict v = decide(r);
    if (const QString site = siteOf(r.page); !site.isEmpty())
        count(site, r.url, r.category, v, r.isPrivate);
    return v.block;
}

void Shield::count(const QString &site, const QUrl &url, const QString &category, const Verdict &v, bool isPrivate)
{
    const QString host = url.host();
    Page &page = m_pages[pageKey(site, isPrivate)];
    Domain &d = page.domains[host];
    d.host = host;
    d.thirdParty = FilterEngine::registrableDomain(host) != site;
    auto &[allowed, blocked] = d.categories[category];
    ++(v.block ? blocked : allowed);
    if (category == u"script" && page.scripts.size() < 400)
        page.scripts.insert(url.toString(QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo).left(400), v.block);

    if (v.block) {
        ++page.counts[v.reason];
        ++m_session[v.reason];
        ++m_unsaved[v.reason];
        if (!m_save.isActive())
            m_save.start();
    }
    // Private browsing adds to the totals, but no site is ever named.
    if (!isPrivate) {
        if (v.block)
            ++m_blockedHosts[host];
        if (m_log.size() >= kLogSize)
            m_log.remove(0, kLogSize / 4);
        m_log.append({++m_serial, QDateTime::currentMSecsSinceEpoch(), site, host,
                      url.toString(QUrl::RemoveUserInfo).left(500), category, v.reason, v.block});
    }
    if (!m_notify.isActive())
        m_notify.start();
}

bool Shield::javaScriptAllowed(const QUrl &page) const
{
    const QString site = siteOf(page);
    return site.isEmpty() || m_rules->option(site, u"javascript"_s) != u"block";
}

bool Shield::isUnwantedNavigation(const QUrl &target, const QUrl &from, bool popup) const
{
    if (!m_settings->flag(popup ? u"blockPopups"_s : u"blockRedirects"_s) || levelFor(from) == u"off")
        return false;
    if (siteOf(target) == siteOf(from) || target.host().isEmpty())
        return false;
    if (const auto a = m_rules->resolve(siteOf(from), target.host(), siteOf(target), true, u"*"_s))
        return *a == u"block";
    for (const QString &category : {u"custom"_s, u"ads"_s, u"trackers"_s}) {
        const auto engine = m_lists->engines().value(category);
        if (!engine)
            continue;
        const QByteArray url = target.toEncoded(), source = from.toEncoded();
        for (const QByteArray &type : popup ? QList<QByteArray>{"popup", "document"} : QList<QByteArray>{"document"})
            if (const int v = engine->check(url, source, type, "GET", category == u"custom"); v & FilterEngine::Block)
                return true;
            else if (category == u"custom" && (v & FilterEngine::Exception))
                return false;
    }
    return false;
}

void Shield::countNavigation(const QUrl &target, const QUrl &from, bool popup, bool isPrivate)
{
    count(siteOf(from), target, popup ? u"popup"_s : u"redirect"_s, {true, popup ? Popup : Redirect}, isPrivate);
}

// ---- cosmetic filtering ---------------------------------------------------

QString Shield::hideScript(const QStringList &selectors, const QStringList &styles)
{
    if (selectors.isEmpty() && styles.isEmpty())
        return {};
    // One rule per selector, so that an unsupported one spoils only itself.
    QString css;
    for (const QString &s : selectors)
        if (!s.contains(u'{') && !s.contains(u'}'))
            css += s + u"{display:none!important}\n"_s;
    for (const QString &s : styles)
        css += s + u'\n';
    const QString json = QString::fromUtf8(QJsonDocument(QJsonArray{css}).toJson(QJsonDocument::Compact));
    // Constructed style sheets are not subject to the page's content policy.
    return u"(()=>{const s=new CSSStyleSheet();s.replaceSync(%1[0]);"
           "document.adoptedStyleSheets=[...document.adoptedStyleSheets,s];})()"_s.arg(json);
}

QString Shield::cosmeticScript(const QUrl &page) const
{
    if (!m_settings->flag(u"cosmeticFiltering"_s) || page.host().isEmpty() || levelFor(page) == u"off")
        return {};
    const bool gentle = levelFor(page) == u"gentle"; // then only what the user chose is hidden
    const QByteArray url = page.toEncoded();
    QSet<QString> hide, except;
    QStringList styles;
    for (auto it = m_lists->engines().cbegin(); it != m_lists->engines().cend(); ++it) {
        if (gentle && it.key() != u"custom")
            continue;
        const auto c = it.value()->cosmetics(url);
        hide.unite({c.hide.begin(), c.hide.end()});
        styles += c.styles;
        except.unite({c.exceptions.begin(), c.exceptions.end()});
    }
    return hideScript(hide.subtract(except).values(), styles);
}

QString Shield::pageScript(const QUrl &page) const
{
    if (const QString level = levelFor(page); page.host().isEmpty() || level == u"off" || level == u"gentle")
        return {};
    QString calls;
    const QByteArray url = page.toEncoded();
    for (const auto &engine : m_lists->engines())
        calls += engine->cosmetics(url).script;
    return calls.isEmpty() ? QString() : u"(()=>{"_s + calls + u"})()";
}

QString Shield::fingerprintScript() const
{
    if (!m_settings->flag(u"fingerprintProtection"_s) || m_settings->text(u"shieldLevel"_s) == u"off")
        return {};
    // X sends signals about the browser along with each sign-in and may refuse it. Changed values
    // contradict what workers and new frames report, which looks like tampering.
    static const QStringList truthful = {u"x.com"_s, u"twitter.com"_s};
    return ::fingerprintScript(truthful + m_rules->sitesWith(u"shield"_s, u"off"_s) + m_rules->sitesWith(u"shield"_s, u"gentle"_s));
}

bool Shield::isDangerous(const QUrl &url) const
{
    const auto engine = m_lists->engines().value(u"malware"_s);
    if (!engine || !m_settings->flag(u"blockDangerous"_s) || url.host().isEmpty() || m_dangerAllowed.contains(url.host()))
        return false;
    const QByteArray address = url.toEncoded();
    return engine->check(address, address, "document", "GET") & FilterEngine::Block;
}

QUrl Shield::cleaned(const QUrl &url) const
{
    if (!url.hasQuery() || !m_settings->flag(u"cleanLinks"_s) || levelFor(url) == u"off")
        return {};
    const auto engine = m_lists->engines().value(u"trackers"_s);
    if (!engine)
        return {};
    const QByteArray address = url.toEncoded();
    QByteArray better;
    engine->check(address, address, "document", "GET", false, &better);
    const QUrl out = QUrl::fromEncoded(better);
    return !better.isEmpty() && out.isValid() && out.host() == url.host() && out != url ? out : QUrl();
}

bool Shield::isTracker(const QString &domain) const
{
    const QByteArray url = "https://" + domain.toLatin1() + "/";
    for (const QString &category : {u"ads"_s, u"trackers"_s})
        if (const auto engine = m_lists->engines().value(category))
            if (engine->check(url, "https://example.org/", "script", "GET") & FilterEngine::Block)
                return true;
    return false;
}

// Returns the classes and ids that were not reported before.
QString Shield::collectorScript()
{
    return uR"JS((()=>{
const seen=window.__aetherSeen||(window.__aetherSeen=new Set()),classes=[],ids=[];
for(const e of document.querySelectorAll('[class],[id]')){
 for(const c of e.classList)if(!seen.has('.'+c)){seen.add('.'+c);classes.push(c)}
 if(e.id&&!seen.has('#'+e.id)){seen.add('#'+e.id);ids.push(e.id)}
 if(classes.length+ids.length>8000)break}
return {classes,ids}})())JS"_s;
}

QString Shield::genericScript(const QUrl &page, const QVariantMap &found) const
{
    if (!m_settings->flag(u"cosmeticFiltering"_s) || page.host().isEmpty() || levelFor(page) == u"off")
        return {};
    if (levelFor(page) == u"gentle")
        return {};
    const QStringList classes = found.value(u"classes"_s).toStringList(), ids = found.value(u"ids"_s).toStringList();
    if (classes.isEmpty() && ids.isEmpty())
        return {};
    const QByteArray url = page.toEncoded();
    QStringList except, hide;
    QList<std::shared_ptr<FilterEngine>> active;
    for (const auto &engine : m_lists->engines()) {
        const auto c = engine->cosmetics(url);
        if (c.genericHide)
            return {};
        except += c.exceptions;
        active.append(engine);
    }
    for (const auto &engine : active)
        hide += engine->genericSelectors(classes, ids, except);
    hide.removeDuplicates();
    return hideScript(hide);
}

// ---- reports ----------------------------------------------------------------

QVariantMap Shield::report(const QUrl &url, bool isPrivate) const
{
    const QString site = siteOf(url);
    const Page page = m_pages.value(pageKey(site, isPrivate));
    QVariantMap out{{u"site"_s, site}, {u"level"_s, levelFor(url)}};
    int blocked = 0;
    for (int r = Ad; r < ReasonCount; ++r) {
        out[reasonName(Reason(r))] = page.counts[r];
        blocked += page.counts[r];
    }
    out[u"blocked"_s] = blocked;
    QVariantList domains;
    for (const Domain &d : page.domains) {
        int a = 0, b = 0;
        QVariantMap categories;
        for (auto it = d.categories.cbegin(); it != d.categories.cend(); ++it) {
            a += it->first;
            b += it->second;
            categories[it.key()] = QVariantMap{{u"allowed"_s, it->first}, {u"blocked"_s, it->second}};
        }
        domains.append(QVariantMap{{u"host"_s, d.host}, {u"thirdParty"_s, d.thirdParty}, {u"allowed"_s, a},
                                   {u"blocked"_s, b}, {u"categories"_s, categories}});
    }
    std::sort(domains.begin(), domains.end(), [](const QVariant &x, const QVariant &y) {
        const QVariantMap a = x.toMap(), b = y.toMap();
        if (a[u"thirdParty"_s] != b[u"thirdParty"_s])
            return !a[u"thirdParty"_s].toBool();
        return a[u"host"_s].toString() < b[u"host"_s].toString();
    });
    out[u"domains"_s] = domains;
    return out;
}

QVariantList Shield::scriptsOn(const QUrl &url, bool isPrivate) const
{
    QVariantList out;
    const Page page = m_pages.value(pageKey(siteOf(url), isPrivate));
    for (auto it = page.scripts.cbegin(); it != page.scripts.cend(); ++it)
        out.append(QVariantMap{{u"url"_s, it.key()}, {u"host"_s, QUrl(it.key()).host()}, {u"name"_s, it.key().section(u'/', 3)}, {u"blocked"_s, it.value()}});
    return out;
}

int Shield::blockedOn(const QUrl &url, bool isPrivate) const
{
    const auto it = m_pages.constFind(pageKey(siteOf(url), isPrivate));
    if (it == m_pages.constEnd())
        return 0;
    int n = 0;
    for (int r = Ad; r < ReasonCount; ++r)
        n += it->counts[r];
    return n;
}

QVariantList Shield::log(const QString &filter, int limit) const
{
    QVariantList out;
    for (auto it = m_log.crbegin(); it != m_log.crend() && out.size() < limit; ++it) {
        if (filter == u"blocked" && !it->blocked)
            continue;
        if (filter == u"script" && it->category != u"script")
            continue;
        out.append(QVariantMap{{u"serial"_s, it->serial}, {u"time"_s, QDateTime::fromMSecsSinceEpoch(it->time)}, {u"site"_s, it->site},
                               {u"host"_s, it->host}, {u"url"_s, it->url}, {u"category"_s, it->category},
                               {u"reason"_s, reasonName(it->reason)}, {u"blocked"_s, it->blocked}});
    }
    return out;
}

QVariantList Shield::topBlocked(int limit) const
{
    QList<std::pair<int, QString>> hosts;
    for (auto it = m_blockedHosts.cbegin(); it != m_blockedHosts.cend(); ++it)
        hosts.append({it.value(), it.key()});
    const qsizetype shown = qBound(qsizetype(0), qsizetype(limit), hosts.size());
    std::partial_sort(hosts.begin(), hosts.begin() + shown, hosts.end(), std::greater<>());
    QVariantList out;
    for (const auto &[n, host] : hosts.first(shown))
        out.append(QVariantMap{{u"host"_s, host}, {u"count"_s, n}});
    return out;
}

QVariantList Shield::daily(int days) const
{
    // Asked again at every update while the page is open; the table changes only in flush().
    const QDate today = QDate::currentDate();
    if (m_dailyFor != std::pair(today, days)) {
        m_daily.clear();
        QSqlQuery q = m_db->run(u"SELECT day, SUM(count) FROM shield_stats WHERE day > ? GROUP BY day"_s,
                                {today.addDays(-days).toString(Qt::ISODate)});
        while (q.next())
            m_daily[q.value(0).toString()] = q.value(1).toLongLong();
        m_dailyFor = {today, days};
    }
    QHash<QString, qint64> found = m_daily;
    for (int r = Ad; r < ReasonCount; ++r)
        found[today.toString(Qt::ISODate)] += m_unsaved[r];
    QVariantList out;
    for (int i = days - 1; i >= 0; --i) {
        const QDate d = today.addDays(-i);
        out.append(QVariantMap{{u"day"_s, d}, {u"count"_s, found.value(d.toString(Qt::ISODate))}});
    }
    return out;
}

QVariantMap Shield::totals() const
{
    QVariantMap out;
    qint64 all = 0;
    for (int r = Ad; r < ReasonCount; ++r) {
        const qint64 n = m_stored.value(reasonName(Reason(r))) + m_unsaved[r];
        out[reasonName(Reason(r))] = n;
        all += n;
    }
    out[u"blocked"_s] = all;
    return out;
}

QVariantMap Shield::session() const
{
    QVariantMap out;
    qint64 all = 0;
    for (int r = Ad; r < ReasonCount; ++r) {
        out[reasonName(Reason(r))] = m_session[r];
        all += m_session[r];
    }
    out[u"blocked"_s] = all;
    return out;
}

void Shield::flush()
{
    m_dailyFor = {};
    const QString day = QDate::currentDate().toString(Qt::ISODate);
    for (int r = Ad; r < ReasonCount; ++r) {
        if (!m_unsaved[r])
            continue;
        const QString name = reasonName(Reason(r));
        m_db->run(u"INSERT INTO shield_stats VALUES(?,?,?) ON CONFLICT(day, reason) DO UPDATE SET"
                  " count=count+excluded.count"_s, {day, name, m_unsaved[r]});
        m_stored[name] += std::exchange(m_unsaved[r], 0);
    }
}

void Shield::clearLog()
{
    m_log.clear();
    m_blockedHosts.clear();
    ++m_revision;
    Q_EMIT activity();
}

void Shield::resetStatistics()
{
    m_db->run(u"DELETE FROM shield_stats"_s);
    m_stored.clear();
    m_dailyFor = {};
    std::fill(std::begin(m_session), std::end(m_session), 0);
    std::fill(std::begin(m_unsaved), std::end(m_unsaved), 0);
    clearLog();
}

void Shield::forgetPrivate()
{
    m_pages.removeIf([](const auto &p) { return p.key().startsWith(u'!'); });
}

// ---- HTTPS and cookies --------------------------------------------------------

QUrl Shield::upgrade(const QUrl &url)
{
    if (!m_settings->flag(u"httpsFirst"_s) || url.scheme() != u"http" || (url.port() != -1 && url.port() != 80))
        return {};
    const QString host = url.host();
    // Machines on the local network rarely have certificates.
    if (!host.contains(u'.') || !QHostAddress(host).isNull() || host.endsWith(u".local") || host.endsWith(u".lan")
        || host.endsWith(u".localhost") || host.endsWith(u".home.arpa") || host.endsWith(u".internal")
        || host.endsWith(u".onion") || m_httpAllowed.contains(host))
        return {};
    m_upgraded.insert(host);
    QUrl https = url;
    https.setScheme(u"https"_s);
    https.setPort(-1);
    return https;
}

void Shield::refreshCookiePolicy()
{
    CookiePolicy p;
    p.blockThirdParty = m_settings->flag(u"blockThirdPartyCookies"_s);
    for (const QVariant &v : m_rules->list()) {
        const QVariantMap r = v.toMap();
        const QString site = r[u"site"_s].toString(), action = m_rules->exact(site, u"*"_s, r[u"category"_s].toString());
        if (r[u"category"_s] == u"cookies"_s) {
            if (site == u"*")
                p.global = action;
            else
                p.sites[site] = action == u"allow";
        } else if (r[u"category"_s] == u"shield"_s && (action == u"off" || action == u"gentle")) {
            p.relaxed.insert(site);
        }
    }
    QWriteLocker lock(&m_cookieLock);
    m_cookies = p;
}

bool Shield::acceptCookie(const QUrl &page, const QUrl &origin, bool thirdParty) const
{
    Q_UNUSED(origin)
    // No use of registrableDomain() here: its cache belongs to the UI thread.
    QReadLocker lock(&m_cookieLock);
    QString host = page.host();
    for (;;) {
        if (const auto it = m_cookies.sites.constFind(host); it != m_cookies.sites.constEnd())
            return *it;
        if (m_cookies.relaxed.contains(host))
            return true;
        const qsizetype dot = host.indexOf(u'.');
        if (dot < 0)
            break;
        host = host.sliced(dot + 1);
    }
    if (m_cookies.global == u"block")
        return false;
    return !thirdParty || !m_cookies.blockThirdParty;
}
