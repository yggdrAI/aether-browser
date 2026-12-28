// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QObject>
#include <QVariantMap>

class Settings;

// Decides when a background tab may be frozen (no CPU, memory kept) or put to
// sleep (memory released, page reloads when opened).
class SuspensionPolicy : public QObject
{
    Q_OBJECT
public:
    struct Tab {
        double idleMinutes = 0;
        bool visible = false, loading = false, audible = false, downloading = false;
        bool isProtected = false;   // chosen by the user
        bool busy = false;          // Chromium: capture, call, developer tools, ...
        bool unsavedInput = false;  // text typed into the page
    };
    enum State { Active, Frozen, Discarded };
    Q_ENUM(State)

    explicit SuspensionPolicy(Settings *settings, QObject *parent = nullptr) : QObject(parent), m_settings(settings) {}

    State decide(const Tab &tab, QString *reason = nullptr) const;
    // Reason that keeps the tab awake whatever its idle time, or empty.
    static QString keptAwakeBy(const Tab &tab);

    // {state: 0|1|2, reason: string}; `now` puts it to sleep at once if allowed.
    Q_INVOKABLE QVariantMap evaluate(const QVariantMap &tab, bool now = false) const;

private:
    Settings *m_settings;
};
