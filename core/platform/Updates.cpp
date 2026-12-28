// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Updates.h"

#include "storage/Settings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QTimer>

#include <memory>

#ifdef AETHER_HAS_OPENSSL
#include <openssl/evp.h>
#endif

using namespace Qt::StringLiterals;

static bool isSigned(const QByteArray &data, const QByteArray &signature, const QByteArray &key)
{
#ifdef AETHER_HAS_OPENSSL
    if (key.size() != 32 || signature.size() != 64)
        return false;
    const auto bytes = [](const QByteArray &b) { return reinterpret_cast<const unsigned char *>(b.constData()); };
    const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> pkey(
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, bytes(key), 32), &EVP_PKEY_free);
    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    return pkey && context && EVP_DigestVerifyInit(context.get(), nullptr, nullptr, nullptr, pkey.get()) == 1
        && EVP_DigestVerify(context.get(), bytes(signature), 64, bytes(data), size_t(data.size())) == 1;
#else
    Q_UNUSED(data) Q_UNUSED(signature) Q_UNUSED(key)
    return false;
#endif
}

Updates::Release Updates::read(const QByteArray &manifest, const QByteArray &signature, const QByteArray &key,
                               const QString &platform, const QDateTime &now, const QDateTime &seen)
{
    const auto refuse = [](const QString &why) { Release r; r.problem = why; return r; };
    // Nothing in the file is looked at before its signature is right.
    if (!isSigned(manifest, QByteArray::fromBase64(signature.trimmed()), key))
        return refuse(tr("The signature does not match."));
    const QJsonObject o = QJsonDocument::fromJson(manifest).object();
    Release r;
    r.version = QVersionNumber::fromString(o[u"version"_s].toString());
    r.released = QDateTime::fromString(o[u"released"_s].toString(), Qt::ISODate);
    r.expires = QDateTime::fromString(o[u"expires"_s].toString(), Qt::ISODate);
    r.notes = o[u"notes"_s].toString().left(4000);
    if (o[u"product"_s].toString() != u"aether-browser" || r.version.isNull() || !r.released.isValid() || !r.expires.isValid())
        return refuse(tr("The release description is not complete."));
    // An old description, though signed, could hide a newer release.
    if (r.expires < now)
        return refuse(tr("The release description has expired."));
    if (seen.isValid() && r.released < seen)
        return refuse(tr("The release description is older than one seen before."));
    for (const QJsonValue &v : o[u"files"_s].toArray()) {
        const QJsonObject f = v.toObject();
        if (f[u"platform"_s].toString() != platform)
            continue;
        r.name = f[u"name"_s].toString();
        r.sha256 = QByteArray::fromHex(f[u"sha256"_s].toString().toLatin1());
        r.size = f[u"size"_s].toInteger();
    }
    if (r.name.isEmpty())
        return refuse(tr("There is no file for this system."));
    if (r.name.contains(u'/') || r.name.contains(u'\\') || r.name.startsWith(u'.') || r.sha256.size() != 32 || r.size <= 0
        || r.size > 1024LL * 1024 * 1024)
        return refuse(tr("The release description is not complete."));
    return r;
}

Updates::Updates(Settings *settings, const QString &directory, QObject *parent)
    : QObject(parent), m_settings(settings), m_directory(directory)
{
#if defined(AETHER_UPDATE_URL) && defined(AETHER_UPDATE_KEY)
    configure(QUrl(QStringLiteral(AETHER_UPDATE_URL)), QByteArray::fromBase64(AETHER_UPDATE_KEY), QStringLiteral(AETHER_UPDATE_PLATFORM));
#endif
}

void Updates::configure(const QUrl &address, const QByteArray &key, const QString &platform)
{
    const bool local = address.host() == u"127.0.0.1";
    m_address = address.scheme() == u"https" || local ? address : QUrl();
    m_key = key;
    m_platform = platform;
}

void Updates::startDaily()
{
    if (!available())
        return;
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] { if (m_settings->flag(u"checkUpdates"_s) && m_state != Loading && m_state != Ready) check(); });
    timer->start(24 * 60 * 60 * 1000);
    if (m_settings->flag(u"checkUpdates"_s))
        QTimer::singleShot(60 * 1000, this, &Updates::check);
}

void Updates::set(State state, const QString &problem)
{
    m_state = state;
    m_problem = problem;
    Q_EMIT changed();
}

QNetworkReply *Updates::get(const QUrl &url, qint64 limit)
{
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setHeader(QNetworkRequest::UserAgentHeader, u"AETHER"_s);
    request.setTransferTimeout(30000);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply, limit](qint64 got, qint64) { if (got > limit) reply->abort(); });
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    return reply;
}

void Updates::check()
{
    if (!available() || m_state == Checking || m_state == Loading)
        return;
    set(Checking);
    QNetworkReply *manifest = get(m_address, 256 * 1024);
    connect(manifest, &QNetworkReply::finished, this, [this, manifest] {
        if (manifest->error() != QNetworkReply::NoError)
            return set(Failed, manifest->errorString());
        const QByteArray text = manifest->readAll();
        QUrl address = m_address;
        address.setPath(address.path() + u".sig");
        QNetworkReply *signature = get(address, 4096);
        connect(signature, &QNetworkReply::finished, this, [this, signature, text] {
            if (signature->error() != QNetworkReply::NoError)
                return set(Failed, signature->errorString());
            const QDateTime seen = QDateTime::fromString(m_settings->text(u"updateSeen"_s), Qt::ISODate);
            m_release = read(text, signature->readAll(), m_key, m_platform, QDateTime::currentDateTimeUtc(), seen);
            if (!m_release.problem.isEmpty())
                return set(Failed, m_release.problem);
            m_settings->set(u"updateSeen"_s, m_release.released.toString(Qt::ISODate));
            // Never an older version, whoever signed it.
            set(m_release.version > QVersionNumber::fromString(QStringLiteral(AETHER_VERSION)) ? Found : Current);
        });
    });
}

void Updates::load()
{
    if (m_state != Found)
        return;
    QDir().mkpath(m_directory);
    m_file = m_directory + u'/' + m_release.name;
    auto part = std::make_shared<QFile>(m_file + u".part");
    if (!part->open(QIODevice::WriteOnly))
        return set(Failed, part->errorString());
    set(Loading);
    auto hash = std::make_shared<QCryptographicHash>(QCryptographicHash::Sha256);
    QNetworkReply *reply = get(m_address.resolved(QUrl(QString::fromLatin1(QUrl::toPercentEncoding(m_release.name)))), m_release.size);
    const auto take = [reply, part, hash] {
        const QByteArray data = reply->readAll();
        hash->addData(data);
        return part->write(data) == data.size();
    };
    connect(reply, &QNetworkReply::readyRead, this, [reply, take] { if (!take()) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, reply, part, hash, take] {
        const bool whole = reply->error() == QNetworkReply::NoError && take() && part->flush() && part->size() == m_release.size;
        const QString error = reply->error() == QNetworkReply::NoError ? tr("The file is not complete.") : reply->errorString();
        part->close();
        if (whole && hash->result() == m_release.sha256) {
            QFile::remove(m_file);
            if (part->rename(m_file))
                return set(Ready);
        }
        part->remove();
        set(Failed, whole ? tr("The file is not the one that was signed.") : error);
    });
}
