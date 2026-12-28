// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QWebEngineUrlRequestInterceptor>

class Settings;
class Shield;

// Connects a browser profile to the Shield. Qt calls it on the UI thread.
class RequestInterceptor : public QWebEngineUrlRequestInterceptor
{
    Q_OBJECT
public:
    RequestInterceptor(Shield *shield, Settings *settings, bool isPrivate, QObject *parent = nullptr)
        : QWebEngineUrlRequestInterceptor(parent), m_shield(shield), m_settings(settings), m_private(isPrivate) {}
    void interceptRequest(QWebEngineUrlRequestInfo &info) override;

private:
    Shield *m_shield;
    Settings *m_settings;
    bool m_private;
};
