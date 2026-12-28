// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class Settings;

// Name lookups of web pages. Encrypted DNS is addressed by number, so that not
// even the provider's own name has to be asked from the network's server.
namespace Network {
struct DnsProvider { const char *id, *name, *note; QStringList templates; };
const QList<DnsProvider> &dnsProviders();
QString dnsTemplateProblem(const QString &address); // empty if usable
}

// Keeps encrypted DNS in force and steps back to the system's server only if
// it has to. Chromium's own fallback mode asks the system's server first until
// it has tested the encrypted one, which made the first page wait for it.
class DnsGuard : public QObject
{
    Q_OBJECT
public:
    explicit DnsGuard(Settings *settings, QObject *parent = nullptr);
    void start();
    // A name was not found. True if it is worth trying once more, now with the
    // system's server: names of a local network are known only there.
    bool tryWithoutEncryption(const QString &host);
    bool encrypted() const { return m_encrypted; }

private:
    void use(bool encrypted);
    void probe();
    QStringList templates() const;
    Settings *m_settings;
    QNetworkAccessManager m_network;
    QTimer m_probeTimer;
    QSet<QString> m_tried;
    bool m_encrypted = false;
};
