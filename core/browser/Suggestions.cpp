// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Suggestions.h"

#include "../storage/Settings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>

using namespace Qt::StringLiterals;

Suggestions::Suggestions(Settings *settings, QObject *parent) : QObject(parent), m_settings(settings)
{
    m_wait.setSingleShot(true);
    m_wait.setInterval(160);
    connect(&m_wait, &QTimer::timeout, this, &Suggestions::send);
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key == u"searchEngine")
            clear();
    });
}

QUrl Suggestions::address(const QString &text) const
{
    static const QHash<QString, QString> known = {
        {u"google"_s, u"https://suggestqueries.google.com/complete/search?client=firefox&q=%1"_s},
        {u"duckduckgo"_s, u"https://duckduckgo.com/ac/?type=list&q=%1"_s},
        {u"brave"_s, u"https://search.brave.com/api/suggest?q=%1"_s},
        {u"wikipedia"_s, u"https://en.wikipedia.org/w/api.php?action=opensearch&limit=6&search=%1"_s},
    };
    const QString pattern = known.value(m_settings->text(u"searchEngine"_s));
    return pattern.isEmpty() ? QUrl() : QUrl(pattern.arg(QString::fromLatin1(QUrl::toPercentEncoding(text))), QUrl::StrictMode);
}

bool Suggestions::mayAsk(const QString &text)
{
    static const QRegularExpression no(u"[:/\\\\@]|\\.\\S|\\S{25,}|\\d{9,}"_s);
    return text.size() >= 2 && text.size() <= 80 && !no.match(text).hasMatch();
}

void Suggestions::ask(const QString &text, bool isPrivate)
{
    m_text = text.trimmed();
    if (m_reply)
        m_reply->abort();
    if (isPrivate || !m_settings->flag(u"searchSuggestions"_s) || !mayAsk(m_text))
        return clear();
    m_wait.start();
}

void Suggestions::clear()
{
    m_wait.stop();
    if (m_reply)
        m_reply->abort();
    m_list.clear();
    Q_EMIT changed();
}

void Suggestions::send()
{
    const QUrl url = address(m_text);
    if (url.isEmpty())
        return;
    QNetworkRequest request(url);
    request.setTransferTimeout(2500);
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Mozilla/5.0"_s);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    QNetworkReply *reply = m_network.get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply != m_reply || reply->error() != QNetworkReply::NoError)
            return;
        m_list = parse(reply->read(64 * 1024));
        Q_EMIT changed();
    });
}

QStringList Suggestions::parse(const QByteArray &json)
{
    QStringList out;
    for (const QJsonValue &v : QJsonDocument::fromJson(json).array().at(1).toArray())
        if (const QString s = v.toString().simplified(); !s.isEmpty() && s.size() < 120 && out.size() < 5)
            out.append(s);
    return out;
}
