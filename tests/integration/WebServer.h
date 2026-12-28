// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QHash>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>

// Small HTTP server that remembers what was asked for. One server answers for
// every host name; pages are looked up by "host/path", then by "/path".
class WebServer : public QTcpServer
{
public:
    struct Answer {
        QByteArray body;
        QByteArray type = "text/html; charset=utf-8";
        QByteArray headers = {};
        int status = 200;
    };
    QHash<QString, Answer> pages;
    QStringList seen;               // "host/path"
    QHash<QString, QByteArray> requests;

    WebServer()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket *s = nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, this, [this, s] { answer(s); });
                connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
            }
        });
    }
    QString url(const QString &hostAndPath) const
    {
        const qsizetype slash = hostAndPath.indexOf(u'/');
        return u"http://" + hostAndPath.left(slash) + u':' + QString::number(serverPort()) + hostAndPath.mid(slash);
    }

private:
    void answer(QTcpSocket *s)
    {
        QByteArray &data = *m_buffers.insert(s, m_buffers.value(s) + s->readAll());
        const qsizetype head = data.indexOf("\r\n\r\n");
        const qsizetype l = data.toLower().indexOf("\r\ncontent-length: ");
        const qsizetype body = l >= 0 && l < head ? data.mid(l + 18, data.indexOf('\r', l + 18) - l - 18).toLongLong() : 0;
        if (head < 0 || data.size() < head + 4 + body)
            return;
        const QByteArray request = m_buffers.take(s);
        const QString path = QString::fromUtf8(request.split(' ').value(1));
        const qsizetype h = request.toLower().indexOf("\r\nhost: ");
        const QString host = QString::fromUtf8(request.mid(h + 8, request.indexOf('\r', h + 8) - h - 8)).section(u':', 0, 0);
        const QString key = host + path.section(u'?', 0, 0);
        seen.append(key);
        requests.insert(key, request);
        Answer a = pages.value(key, pages.value(path.section(u'?', 0, 0), {"not found", "text/plain", {}, 404}));
        a.body.replace("PORT", QByteArray::number(serverPort()));
        a.headers.replace("PORT", QByteArray::number(serverPort()));
        s->write("HTTP/1.1 " + QByteArray::number(a.status) + " X\r\nContent-Type: " + a.type + "\r\nContent-Length: "
                 + QByteArray::number(a.body.size()) + "\r\nConnection: close\r\nCache-Control: no-store\r\n" + a.headers + "\r\n" + a.body);
        s->disconnectFromHost();
    }
    QHash<QTcpSocket *, QByteArray> m_buffers;
};
