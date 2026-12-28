// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QLocalServer>
#include <QObject>

// One browser per data directory. Later starts hand over what they were asked
// to do and leave.
class SingleInstance : public QObject
{
    Q_OBJECT
public:
    explicit SingleInstance(const QString &dataDir, QObject *parent = nullptr);
    // True if a running instance accepted the message.
    bool forward(const QByteArray &message) const;
    bool listen();

Q_SIGNALS:
    void received(const QByteArray &message);

private:
    QString m_path;
    QLocalServer m_server;
};
