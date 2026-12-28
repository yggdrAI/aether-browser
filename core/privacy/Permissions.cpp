// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Permissions.h"

#include "../browser/Workspaces.h"
#include "../storage/Database.h"
#include "../storage/Settings.h"

#include <QWebEnginePermission>

using namespace Qt::StringLiterals;

Permissions::Permissions(Database *db, Settings *settings, QObject *parent)
    : QObject(parent), m_db(db), m_settings(settings) {}

QStringList Permissions::kindsOf(int type)
{
    using T = QWebEnginePermission::PermissionType;
    switch (T(type)) {
    case T::MediaAudioCapture: return {u"Microphone"_s};
    case T::MediaVideoCapture: return {u"Camera"_s};
    case T::MediaAudioVideoCapture: return {u"Camera"_s, u"Microphone"_s};
    case T::DesktopVideoCapture:
    case T::DesktopAudioVideoCapture: return {u"Screen"_s};
    case T::Notifications: return {u"Notifications"_s};
    case T::Geolocation: return {u"Location"_s};
    case T::ClipboardReadWrite: return {u"Clipboard"_s};
    case T::LocalFontsAccess: return {u"Fonts"_s};
    case T::MouseLock: return {u"Pointer"_s};
    default: return {};
    }
}

QString Permissions::label(const QString &kind)
{
    static const QHash<QString, QString> labels = {
        {u"Microphone"_s, tr("use your microphone")}, {u"Camera"_s, tr("use your camera")},
        {u"Screen"_s, tr("record your screen")}, {u"Notifications"_s, tr("show notifications")},
        {u"Location"_s, tr("know your location")}, {u"Clipboard"_s, tr("read your clipboard")},
        {u"Fonts"_s, tr("list your installed fonts")}, {u"Pointer"_s, tr("hide and capture the mouse pointer")}};
    return labels.value(kind, kind);
}

QString Permissions::originOf(const QUrl &url)
{
    return url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo).toString();
}

QString Permissions::decide(const QString &profile, const QUrl &url, const QStringList &kinds) const
{
    if (kinds.isEmpty())
        return u"block"_s;
    const QString origin = originOf(url);
    bool all = true;
    for (const QString &kind : kinds) {
        QVariant state;
        if (const auto it = m_memory.constFind(profile + u'|' + origin + u'|' + kind); it != m_memory.constEnd())
            state = *it ? u"allow"_s : u"block"_s;
        else
            state = m_db->scalar(u"SELECT state FROM permissions WHERE profile=? AND origin=? AND kind=?"_s,
                                 {profile, origin, kind});
        if (state.toString() == u"block")
            return u"block"_s;
        if (state.toString() == u"allow")
            continue;
        if (m_settings->value(u"perm"_s + kind).toString() == u"block")
            return u"block"_s;
        all = false;
    }
    return all ? u"allow"_s : u"ask"_s;
}

void Permissions::remember(const QString &profile, const QUrl &url, const QStringList &kinds, bool allow)
{
    const QString origin = originOf(url);
    for (const QString &kind : kinds) {
        if (Workspaces::isEphemeral(profile))
            m_memory[profile + u'|' + origin + u'|' + kind] = allow;
        else
            m_db->run(u"INSERT OR REPLACE INTO permissions VALUES(?,?,?,?)"_s,
                      {profile, origin, kind, allow ? u"allow"_s : u"block"_s});
    }
    bump();
}

void Permissions::forget(const QString &profile, const QString &origin, const QString &kind)
{
    m_memory.remove(profile + u'|' + origin + u'|' + kind);
    m_db->run(u"DELETE FROM permissions WHERE profile=? AND origin=? AND kind=?"_s, {profile, origin, kind});
    bump();
}

void Permissions::forgetSite(const QUrl &url)
{
    const QString origin = originOf(url);
    m_memory.removeIf([&](const auto &e) { return e.key().section(u'|', 1, 1) == origin; });
    m_db->run(u"DELETE FROM permissions WHERE origin=?"_s, {origin});
    bump();
}

void Permissions::forgetProfile(const QString &profile)
{
    m_memory.removeIf([&](const auto &e) { return e.key().startsWith(profile + u'|'); });
    m_db->run(u"DELETE FROM permissions WHERE profile=?"_s, {profile});
    bump();
}

void Permissions::clear()
{
    m_memory.clear();
    m_db->run(u"DELETE FROM permissions"_s);
    bump();
}

QVariantList Permissions::list() const
{
    QVariantList out;
    QSqlQuery q = m_db->run(u"SELECT profile, origin, kind, state FROM permissions ORDER BY origin, kind"_s);
    while (q.next())
        out.append(QVariantMap{{u"profile"_s, q.value(0)}, {u"origin"_s, q.value(1)}, {u"kind"_s, q.value(2)},
                               {u"state"_s, q.value(3)}});
    return out;
}

QVariantList Permissions::forSite(const QString &profile, const QUrl &url) const
{
    const QString origin = originOf(url);
    QVariantList out;
    for (const QVariant &v : list())
        if (v.toMap()[u"origin"_s] == origin && v.toMap()[u"profile"_s] == profile)
            out.append(v);
    for (auto it = m_memory.cbegin(); it != m_memory.cend(); ++it)
        if (it.key().startsWith(profile + u'|' + origin + u'|'))
            out.append(QVariantMap{{u"profile"_s, profile}, {u"origin"_s, origin},
                                   {u"kind"_s, it.key().section(u'|', 2)},
                                   {u"state"_s, it.value() ? u"allow"_s : u"block"_s}});
    return out;
}
