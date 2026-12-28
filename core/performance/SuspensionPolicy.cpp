// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "SuspensionPolicy.h"

#include "../storage/Settings.h"

using namespace Qt::StringLiterals;

QString SuspensionPolicy::keptAwakeBy(const Tab &t)
{
    if (t.visible)
        return tr("in use");
    if (t.isProtected)
        return tr("kept awake by you");
    if (t.audible)
        return tr("playing sound");
    if (t.downloading)
        return tr("downloading");
    if (t.loading)
        return tr("loading");
    if (t.unsavedInput)
        return tr("unsaved input");
    if (t.busy)
        return tr("active task");
    return {};
}

SuspensionPolicy::State SuspensionPolicy::decide(const Tab &t, QString *reason) const
{
    const QString awake = keptAwakeBy(t);
    if (reason)
        *reason = awake;
    if (!awake.isEmpty() || !m_settings->flag(u"suspendEnabled"_s))
        return Active;
    if (t.idleMinutes >= m_settings->get<int>(u"suspendMinutes"_s))
        return Discarded;
    if (t.idleMinutes >= m_settings->get<int>(u"freezeMinutes"_s))
        return Frozen;
    return Active;
}

QVariantMap SuspensionPolicy::evaluate(const QVariantMap &m, bool now) const
{
    const Tab t{m[u"idleMinutes"_s].toDouble(), m[u"visible"_s].toBool(), m[u"loading"_s].toBool(),
                m[u"audible"_s].toBool(), m[u"downloading"_s].toBool(), m[u"protected"_s].toBool(),
                m[u"busy"_s].toBool(), m[u"unsavedInput"_s].toBool()};
    QString reason;
    State state = decide(t, &reason);
    if (now && reason.isEmpty())
        state = Discarded;
    return {{u"state"_s, state}, {u"reason"_s, reason}};
}
