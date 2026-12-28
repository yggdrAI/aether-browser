// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QHash>
#include <QObject>

#include <memory>

class QWebEngineNotification;

// Desktop notifications through org.freedesktop.Notifications.
class Notifier : public QObject
{
    Q_OBJECT
public:
    explicit Notifier(QObject *parent = nullptr);
    void show(const QString &title, const QString &text);
    void showWeb(QWebEngineNotification *notification);

private Q_SLOTS:
    void onAction(uint id, const QString &action);
    void onClosed(uint id, uint reason);

private:
    uint send(const QString &title, const QString &text, bool clickable);
    QHash<uint, QWebEngineNotification *> m_web;
};
