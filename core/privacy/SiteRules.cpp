// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "SiteRules.h"

#include "../storage/Database.h"

using namespace Qt::StringLiterals;

SiteRules::SiteRules(Database *db, QObject *parent) : QObject(parent), m_db(db)
{
    QSqlQuery q = db->run(u"SELECT site, target, category, action FROM site_rules"_s);
    while (q.next())
        m_stored.rules[{q.value(0).toString(), q.value(1).toString(), q.value(2).toString()}] = q.value(3).toString();
}

bool SiteRules::isValid(const QString &category, const QString &action)
{
    if (category == u"shield")
        return action == u"off" || action == u"gentle" || action == u"standard" || action == u"strict";
    static const QStringList known = {u"*"_s, u"script"_s, u"image"_s, u"style"_s, u"font"_s, u"media"_s, u"frame"_s,
                                      u"xhr"_s, u"other"_s, u"javascript"_s, u"cookies"_s, u"popup"_s};
    return known.contains(category) && (action == u"allow" || action == u"block");
}

const QString *SiteRules::find(const Key &key) const
{
    if (const auto it = m_temporary.rules.find(key); it != m_temporary.rules.end())
        return &it->second;
    if (const auto it = m_stored.rules.find(key); it != m_stored.rules.end())
        return &it->second;
    return nullptr;
}

std::optional<QString> SiteRules::resolve(const QString &site, const QString &host, const QString &domain,
                                          bool thirdParty, const QString &category) const
{
    if (m_temporary.isEmpty() && m_stored.isEmpty())
        return {};
    static const QString any = u"*"_s;
    const QString party = thirdParty ? u"@3p"_s : u"@1p"_s;
    for (const QString *s : {&site, &any})
        for (const QString *t : {&host, &domain, &party, &any})
            for (const QString *c : {&category, &any})
                if (const QString *action = find({*s, *t, *c}))
                    return *action;
    return {};
}

QString SiteRules::exact(const QString &site, const QString &target, const QString &category) const
{
    const QString *a = find({site, target, category});
    return a ? *a : QString();
}

QStringList SiteRules::sitesWith(const QString &category, const QString &action) const
{
    QStringList out;
    for (const Table *t : {&m_temporary, &m_stored})
        for (const auto &[key, value] : t->rules)
            if (key[2] == category && key[1] == u"*" && key[0] != u"*" && exact(key[0], key[1], key[2]) == action && !out.contains(key[0]))
                out.append(key[0]);
    return out;
}

QString SiteRules::option(const QString &site, const QString &category) const
{
    const QString own = exact(site, u"*"_s, category);
    return own.isEmpty() ? exact(u"*"_s, u"*"_s, category) : own;
}

bool SiteRules::isTemporary(const QString &site, const QString &target, const QString &category) const
{
    return m_temporary.rules.contains({site, target, category});
}

void SiteRules::set(const QString &site, const QString &target, const QString &category, const QString &action,
                    bool temporary)
{
    if (site.isEmpty() || target.isEmpty() || !isValid(category, action)) {
        qWarning("rejected site rule %s", qPrintable(category + u'=' + action));
        return;
    }
    const Key key{site, target, category};
    if (temporary) {
        m_temporary.rules[key] = action;
    } else {
        m_temporary.rules.erase(key);
        m_stored.rules[key] = action;
        m_db->run(u"INSERT OR REPLACE INTO site_rules VALUES(?,?,?,?)"_s, {site, target, category, action});
    }
    bump();
}

void SiteRules::remove(const QString &site, const QString &target, const QString &category)
{
    m_temporary.rules.erase({site, target, category});
    if (m_stored.rules.erase({site, target, category}))
        m_db->run(u"DELETE FROM site_rules WHERE site=? AND target=? AND category=?"_s, {site, target, category});
    bump();
}

void SiteRules::resetSite(const QString &site)
{
    const auto match = [&](const auto &r) { return r.first[0] == site; };
    std::erase_if(m_temporary.rules, match);
    if (std::erase_if(m_stored.rules, match))
        m_db->run(u"DELETE FROM site_rules WHERE site=?"_s, {site});
    bump();
}

void SiteRules::clearTemporary()
{
    m_temporary.rules.clear();
    bump();
}

void SiteRules::clearAll()
{
    m_temporary.rules.clear();
    m_stored.rules.clear();
    m_db->run(u"DELETE FROM site_rules"_s);
    bump();
}

QVariantList SiteRules::list(const QString &site) const
{
    QVariantList out;
    const auto collect = [&](const Table &table, bool temporary) {
        for (const auto &[key, action] : table.rules)
            if (site.isEmpty() || key[0] == site)
                out.append(QVariantMap{{u"site"_s, key[0]}, {u"target"_s, key[1]}, {u"category"_s, key[2]},
                                       {u"action"_s, action}, {u"temporary"_s, temporary}});
    };
    collect(m_temporary, true);
    collect(m_stored, false);
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap x = a.toMap(), y = b.toMap();
        for (const QString &k : {u"site"_s, u"target"_s, u"category"_s})
            if (x[k] != y[k])
                return x[k].toString() < y[k].toString();
        return false;
    });
    return out;
}
