// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "SingleInstance.h"

#include <QCryptographicHash>
#include <QLocalSocket>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace {
constexpr qint64 kMaxMessage = 1024 * 1024;
}

SingleInstance::SingleInstance(const QString &dataDir, QObject *parent) : QObject(parent)
{
    const QByteArray id = QCryptographicHash::hash(dataDir.toUtf8(), QCryptographicHash::Sha256).toHex().left(12);
    m_path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/aether-" + QString::fromLatin1(id);
    // Only programs of the same user may connect.
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *s = m_server.nextPendingConnection()) {
            connect(s, &QLocalSocket::disconnected, this, [this, s] {
                if (s->bytesAvailable() <= kMaxMessage)
                    Q_EMIT received(s->readAll());
                s->deleteLater();
            });
        }
    });
}

bool SingleInstance::forward(const QByteArray &message) const
{
    QLocalSocket s;
    s.connectToServer(m_path);
    if (!s.waitForConnected(500))
        return false;
    s.write(message);
    const bool sent = s.waitForBytesWritten(2000);
    s.disconnectFromServer();
    if (s.state() != QLocalSocket::UnconnectedState)
        s.waitForDisconnected(1000);
    return sent;
}

bool SingleInstance::listen()
{
    // Nobody answered, so what is left there belongs to a crashed instance.
    QLocalServer::removeServer(m_path);
    return m_server.listen(m_path);
}
