// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "platform/Network.h"

#include "../storage/Settings.h"

#include <QNetworkReply>
#include <QUrl>
#include <QWebEngineGlobalSettings>

#include <memory>
#include <utility>

using namespace Qt::StringLiterals;

const QList<Network::DnsProvider> &Network::dnsProviders()
{
    static const QList<DnsProvider> list = {
        {"cloudflare-security", "Cloudflare, blocks malware", QT_TRANSLATE_NOOP("Network", "Refuses addresses known for malware and phishing."),
         {u"https://1.1.1.2/dns-query"_s, u"https://1.0.0.2/dns-query"_s}},
        {"cloudflare", "Cloudflare", "", {u"https://1.1.1.1/dns-query"_s, u"https://1.0.0.1/dns-query"_s}},
        {"quad9", "Quad9, blocks malware", QT_TRANSLATE_NOOP("Network", "A Swiss foundation. Refuses addresses known for malware."),
         {u"https://9.9.9.9/dns-query"_s, u"https://149.112.112.112/dns-query"_s}},
        {"adguard", "AdGuard, blocks ads", QT_TRANSLATE_NOOP("Network", "Also refuses many advertising servers."),
         {u"https://94.140.14.14/dns-query"_s, u"https://94.140.15.15/dns-query"_s}},
        {"google", "Google", "", {u"https://8.8.8.8/dns-query"_s, u"https://8.8.4.4/dns-query"_s}},
    };
    return list;
}

QString Network::dnsTemplateProblem(const QString &address)
{
    const QUrl url(address.trimmed().remove(u"{?dns}"_s), QUrl::StrictMode);
    return url.isValid() && url.scheme() == u"https" && !url.host().isEmpty() ? QString() : u"https://…/dns-query"_s;
}

DnsGuard::DnsGuard(Settings *settings, QObject *parent) : QObject(parent), m_settings(settings)
{
    m_probeTimer.setSingleShot(true);
    connect(&m_probeTimer, &QTimer::timeout, this, &DnsGuard::probe);
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key.startsWith(u"dns")) {
            m_tried.clear();
            start();
        }
    });
}

void DnsGuard::start()
{
    use(true);
    m_probeTimer.start(300); // opening a connection costs time the first window needs
}

QStringList DnsGuard::templates() const
{
    if (m_settings->text(u"dnsMode"_s) == u"system")
        return {};
    const QString provider = m_settings->text(u"dnsProvider"_s), own = m_settings->text(u"dnsCustom"_s).trimmed();
    if (provider == u"custom")
        return Network::dnsTemplateProblem(own).isEmpty() ? QStringList{own} : QStringList();
    for (const Network::DnsProvider &p : Network::dnsProviders())
        if (provider == QLatin1StringView(p.id))
            return p.templates;
    return {};
}

void DnsGuard::use(bool encrypted)
{
    using namespace QWebEngineGlobalSettings;
    const QStringList servers = templates();
    m_encrypted = encrypted && !servers.isEmpty();
    if (!setDnsMode({m_encrypted ? SecureDnsMode::SecureOnly : SecureDnsMode::SystemOnly, m_encrypted ? servers : QStringList()}))
        qWarning("Chromium refused the DNS settings.");
}

bool DnsGuard::tryWithoutEncryption(const QString &host)
{
    if (!m_encrypted || m_settings->text(u"dnsMode"_s) != u"secure" || m_tried.contains(host))
        return false;
    m_tried.insert(host);
    use(false);
    m_probeTimer.start(5000);
    return true;
}

// Asks the provider for example.com. While it does not answer, the system's
// server is used and the question repeated every minute.
void DnsGuard::probe()
{
    m_probeTimer.stop();
    if (m_settings->text(u"dnsMode"_s) != u"secure")
        return;
    const QStringList servers = templates();
    if (servers.isEmpty())
        return;
    auto open = std::make_shared<int>(int(servers.size()));
    auto answered = std::make_shared<bool>(false);
    for (const QString &server : servers) {
        QNetworkRequest request(QUrl(QString(server).remove(u"{?dns}"_s) + u"?dns=AAABAAABAAAAAAAAB2V4YW1wbGUDY29tAAABAAE"));
        request.setRawHeader("Accept", "application/dns-message");
        request.setTransferTimeout(4000);
        QNetworkReply *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, open, answered] {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError && !std::exchange(*answered, true) && !m_encrypted)
                use(true);
            if (--*open == 0 && !*answered) {
                if (m_encrypted)
                    use(false);
                m_probeTimer.start(60000);
            }
        });
    }
}
