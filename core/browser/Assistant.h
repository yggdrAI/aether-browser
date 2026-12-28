// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QVariantList>

class QNetworkReply;
class Settings;
class Vault;

// A conversation with a language model of the user's choice: Claude with an own
// key, or any server that speaks the OpenAI protocol, such as Ollama on this
// computer. Off until chosen. A page's text is sent only when the user asks.
class Assistant : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY setupChanged)       // a provider and model are set
    Q_PROPERTY(QString host READ host NOTIFY setupChanged)       // where text goes
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY busyChanged)
    Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged) // [{role, text, page}]
public:
    Assistant(Settings *settings, Vault *vault, QObject *parent = nullptr);
    bool ready() const;
    QString host() const;
    bool busy() const { return m_reply || m_waiting; }
    QString error() const { return m_error; }
    QVariantList messages() const { return m_messages; }

    // page: {title, url, text}, or empty to send the question alone.
    Q_INVOKABLE void ask(const QString &question, const QVariantMap &page = {});
    Q_INVOKABLE void stop();
    Q_INVOKABLE void clear();
    // Why an address cannot be used, or empty.
    Q_INVOKABLE static QString addressProblem(const QString &address);
    void setClaudeAddress(const QUrl &url) { m_claude = url; } // for tests

    static constexpr auto kClaudeModel = "claude-opus-5-6";

Q_SIGNALS:
    void setupChanged();
    void busyChanged();
    void messagesChanged();

private:
    bool claude() const;
    QUrl address() const;
    void send(const QString &key);
    void read();
    void finish();
    void fail(const QString &text);
    Settings *m_settings;
    Vault *m_vault;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QUrl m_claude{QStringLiteral("https://api.anthropic.com/v1/messages")};
    QVariantList m_messages;
    QByteArray m_buffer, m_failure;
    QString m_error;
    bool m_waiting = false;
    int m_turn = 0;
};
