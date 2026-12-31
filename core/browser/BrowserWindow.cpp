// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "BrowserWindow.h"

#include "Workspaces.h"

using namespace Qt::StringLiterals;

BrowserWindow::BrowserWindow(Workspaces *workspaces, bool isPrivate, const QString &fixedProfile, QObject *parent)
    : QObject(parent), m_workspaces(workspaces), m_private(isPrivate), m_fixedProfile(fixedProfile)
{
    static int serial = 0;
    if (isPrivate) // no window knows what another one did
        m_ownPrivate = u"@private-"_s + QString::number(++serial);
    m_tabs.setWorkspace(workspaces->idAt(0));
    // Private tabs are gone when they are closed.
    m_tabs.setRemembersClosed(!isPrivate);
}

QString BrowserWindow::profileFor(const QString &workspace) const
{
    if (m_private)
        return m_ownPrivate;
    const QString own = m_workspaces->get(workspace).value(u"profile"_s).toString();
    // A window opened for a profile still leaves in-memory workspaces alone.
    if (!m_fixedProfile.isEmpty() && !Workspaces::isEphemeral(own))
        return m_fixedProfile;
    return own.isEmpty() ? u"default"_s : own;
}

int BrowserWindow::open(const QUrl &url, bool activate, int after)
{
    return m_tabs.add(url, profileFor(m_tabs.workspace()), activate, after);
}
