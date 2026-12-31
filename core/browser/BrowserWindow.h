// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "TabModel.h"

#include <QObject>

class Workspaces;

// What one browser window works with; its look is ui/browser/BrowserWindow.qml.
class BrowserWindow : public QObject
{
    Q_OBJECT
    Q_PROPERTY(TabModel *tabs READ tabs CONSTANT)
    Q_PROPERTY(bool isPrivate READ isPrivate CONSTANT)
    Q_PROPERTY(QString fixedProfile READ fixedProfile CONSTANT)
public:
    BrowserWindow(Workspaces *workspaces, bool isPrivate, const QString &fixedProfile, QObject *parent = nullptr);
    TabModel *tabs() { return &m_tabs; }
    bool isPrivate() const { return m_private; }
    QString fixedProfile() const { return m_fixedProfile; }

    // The profile new tabs of a workspace use in this window.
    Q_INVOKABLE QString profileFor(const QString &workspace) const;
    Q_INVOKABLE int open(const QUrl &url, bool activate = true, int after = 0);

private:
    Workspaces *m_workspaces;
    TabModel m_tabs;
    bool m_private;
    QString m_fixedProfile, m_ownPrivate;
};
