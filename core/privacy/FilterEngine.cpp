// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "FilterEngine.h"

#include "aether_filter.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

namespace {
const uint8_t *raw(const QByteArray &b) { return reinterpret_cast<const uint8_t *>(b.constData()); }

QByteArray take(AetherBytes bytes)
{
    const QByteArray out(reinterpret_cast<const char *>(bytes.data), qsizetype(bytes.len));
    aether_bytes_free(bytes);
    return out;
}

QStringList strings(const QJsonValue &v)
{
    QStringList out;
    for (const QJsonValue &s : v.toArray())
        out.append(s.toString());
    return out;
}
}

std::shared_ptr<FilterEngine> FilterEngine::compile(const QByteArray &plain, const QByteArray &builtin, const QByteArray &trusted)
{
    AetherFilter *h = aether_filter_new(raw(plain), size_t(plain.size()), raw(builtin), size_t(builtin.size()),
                                        raw(trusted), size_t(trusted.size()));
    return h ? std::shared_ptr<FilterEngine>(new FilterEngine(h)) : nullptr;
}

std::shared_ptr<FilterEngine> FilterEngine::load(const QByteArray &data)
{
    AetherFilter *h = aether_filter_deserialize(raw(data), size_t(data.size()));
    return h ? std::shared_ptr<FilterEngine>(new FilterEngine(h)) : nullptr;
}

FilterEngine::~FilterEngine() { aether_filter_free(m_handle); }

QByteArray FilterEngine::serialize() const { return take(aether_filter_serialize(m_handle)); }

int FilterEngine::check(const QByteArray &url, const QByteArray &source, const QByteArray &type,
                        const QByteArray &method, bool reportExceptions, QByteArray *rewritten) const
{
    AetherBytes address{};
    const int verdict = int(aether_filter_check(m_handle, raw(url), size_t(url.size()), raw(source), size_t(source.size()),
                                   raw(type), size_t(type.size()), raw(method), size_t(method.size()), reportExceptions,
                                   rewritten ? &address : nullptr));
    if (address.data)
        *rewritten = take(address);
    return verdict;
}

FilterEngine::Cosmetics FilterEngine::cosmetics(const QByteArray &url) const
{
    const QJsonObject o =
        QJsonDocument::fromJson(take(aether_filter_cosmetics(m_handle, raw(url), size_t(url.size())))).object();
    QStringList styles;
    for (const QJsonValue &s : o[u"styles"_s].toArray())
        styles.append(s[0].toString() + u'{' + s[1].toString() + u'}');
    return {strings(o[u"hide"_s]), styles, o[u"script"_s].toString(), strings(o[u"exceptions"_s]), o[u"generichide"_s].toBool()};
}

QStringList FilterEngine::genericSelectors(const QStringList &classes, const QStringList &ids,
                                           const QStringList &exceptions) const
{
    const QByteArray q = QJsonDocument(QJsonObject{{u"classes"_s, QJsonArray::fromStringList(classes)},
                                                   {u"ids"_s, QJsonArray::fromStringList(ids)},
                                                   {u"exceptions"_s, QJsonArray::fromStringList(exceptions)}})
                             .toJson(QJsonDocument::Compact);
    return strings(QJsonDocument::fromJson(take(aether_filter_generic_selectors(m_handle, raw(q), size_t(q.size()))))
                       .array());
}

FilterEngine::RuleKind FilterEngine::ruleKind(const QString &rule)
{
    const QByteArray r = rule.toUtf8();
    return RuleKind(aether_rule_kind(raw(r), size_t(r.size())));
}

QJsonObject FilterEngine::summary(const QByteArray &list)
{
    return QJsonDocument::fromJson(take(aether_list_summary(raw(list), size_t(list.size())))).object();
}

QString FilterEngine::registrableDomain(const QString &host)
{
    static QHash<QString, QString> cache;
    if (const auto it = cache.constFind(host); it != cache.constEnd())
        return *it;
    if (cache.size() > 4000)
        cache.clear();
    const QByteArray h = host.toUtf8();
    QString domain = QString::fromUtf8(take(aether_registrable_domain(raw(h), size_t(h.size()))));
    if (domain.isEmpty())
        domain = host;
    cache.insert(host, domain);
    return domain;
}
