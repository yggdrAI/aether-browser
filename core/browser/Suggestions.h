// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>

class QNetworkReply;
class Settings;

// Completions from the chosen search engine. They cost privacy, because the
// engine sees the typing, so nothing is sent until the user switches them on.
class Suggestions : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList list READ list NOTIFY changed)
    Q_PROPERTY(bool supported READ supported NOTIFY changed) // by the chosen engine
public:
    explicit Suggestions(Settings *settings, QObject *parent = nullptr);
    QStringList list() const { return m_list; }
    bool supported() const { return !address({}).isEmpty(); }
    // Text that looks like an address, a path or a secret is never sent.
    Q_INVOKABLE void ask(const QString &text, bool isPrivate);
    Q_INVOKABLE void clear();
    static bool mayAsk(const QString &text);
    static QStringList parse(const QByteArray &json);

Q_SIGNALS:
    void changed();

private:
    QUrl address(const QString &text) const;
    void send();
    Settings *m_settings;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QTimer m_wait;
    QString m_text;
    QStringList m_list;
};
