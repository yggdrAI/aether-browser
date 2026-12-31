// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#ifdef AETHER_HAS_LIBSECRET
#include <libsecret/secret.h>
#endif

#include "Vault.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJSEngine>
#include <QPointer>
#include <QVariantMap>
#include <QtConcurrentRun>

using namespace Qt::StringLiterals;

namespace {
const QString kService = u"aether-service:"_s; // origin of the keys of services

#ifdef AETHER_HAS_LIBSECRET
const SecretSchema *schema()
{
    static const SecretSchema s = {"io.github.aether.Login", SECRET_SCHEMA_NONE,
                                   {{"origin", SECRET_SCHEMA_ATTRIBUTE_STRING}, {"user", SECRET_SCHEMA_ATTRIBUTE_STRING}},
                                   0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    return &s;
}
#endif

QList<QPair<QString, QString>> readLogins(const QString &origin)
{
    QList<QPair<QString, QString>> out;
#ifdef AETHER_HAS_LIBSECRET
    GHashTable *want = origin.isEmpty() ? secret_attributes_build(schema(), nullptr)
                                        : secret_attributes_build(schema(), "origin", origin.toUtf8().constData(), nullptr);
    GError *error = nullptr;
    GList *found = secret_password_searchv_sync(schema(), want, SECRET_SEARCH_ALL, nullptr, &error);
    g_hash_table_unref(want);
    g_clear_error(&error);
    for (GList *i = found; i; i = i->next) {
        GHashTable *a = secret_retrievable_get_attributes(SECRET_RETRIEVABLE(i->data));
        const QString o = QString::fromUtf8(static_cast<const char *>(g_hash_table_lookup(a, "origin")));
        if (!o.startsWith(kService))
            out.append({o, QString::fromUtf8(static_cast<const char *>(g_hash_table_lookup(a, "user")))});
        g_hash_table_unref(a);
    }
    g_list_free_full(found, g_object_unref);
#else
    Q_UNUSED(origin)
#endif
    return out;
}

QString readSecret(const QString &origin, const QString &user)
{
    QString out;
#ifdef AETHER_HAS_LIBSECRET
    GError *error = nullptr;
    gchar *text = secret_password_lookup_sync(schema(), nullptr, &error, "origin", origin.toUtf8().constData(),
                                              "user", user.toUtf8().constData(), nullptr);
    g_clear_error(&error);
    out = QString::fromUtf8(text);
    secret_password_free(text); // wipes it
#else
    Q_UNUSED(origin) Q_UNUSED(user)
#endif
    return out;
}

QString writeSecret(const QString &origin, const QString &user, const QString &secret)
{
#ifdef AETHER_HAS_LIBSECRET
    GError *error = nullptr;
    const QByteArray label = (u"AETHER: "_s + (user.isEmpty() ? origin : user + u" at " + origin)).toUtf8();
    const bool ok = secret_password_store_sync(schema(), SECRET_COLLECTION_DEFAULT, label.constData(), secret.toUtf8().constData(),
                                               nullptr, &error, "origin", origin.toUtf8().constData(), "user",
                                               user.toUtf8().constData(), nullptr);
    const QString text = error ? QString::fromUtf8(error->message) : QString();
    g_clear_error(&error);
    return ok ? QString() : text.isEmpty() ? u"?"_s : text;
#else
    Q_UNUSED(origin) Q_UNUSED(user) Q_UNUSED(secret)
    return u"libsecret"_s;
#endif
}

void eraseSecret(const QString &origin, const QString &user)
{
#ifdef AETHER_HAS_LIBSECRET
    GError *error = nullptr;
    secret_password_clear_sync(schema(), nullptr, &error, "origin", origin.toUtf8().constData(), "user",
                               user.toUtf8().constData(), nullptr);
    g_clear_error(&error);
#else
    Q_UNUSED(origin) Q_UNUSED(user)
#endif
}
}

Vault::Vault(QObject *parent) : QObject(parent) {}

bool Vault::available()
{
#ifdef AETHER_HAS_LIBSECRET
    return true;
#else
    return false;
#endif
}

template <typename Work, typename Done> void Vault::run(Work work, Done done)
{
    if (m_memoryOnly) {
        QMetaObject::invokeMethod(this, [work, done] { done(work()); }, Qt::QueuedConnection);
        return;
    }
    QtConcurrent::run(work).then(this, done);
}

// Answers a function from QML; the page that asked may be gone by now.
static void answer(QObject *self, QJSValue done, const QVariant &value)
{
    if (QJSEngine *engine = qjsEngine(self); engine && done.isCallable())
        done.call({engine->toScriptValue(value)});
}

void Vault::logins(const QString &origin, const QJSValue &done)
{
    using Logins = QList<QPair<QString, QString>>;
    run([this, origin, memory = m_memoryOnly]() -> Logins {
        if (!memory)
            return readLogins(origin);
        Logins out;
        for (auto it = m_memory.cbegin(); it != m_memory.cend(); ++it)
            if (!it.key().first.startsWith(kService) && (origin.isEmpty() || it.key().first == origin))
                out.append(it.key());
        return out;
    }, [this, done](const Logins &found) {
        QVariantList out;
        for (const auto &[o, user] : found)
            out.append(QVariantMap{{u"origin"_s, o}, {u"user"_s, user}});
        answer(this, done, out);
    });
}

void Vault::password(const QString &origin, const QString &user, const QJSValue &done)
{
    run([this, origin, user, memory = m_memoryOnly] { return memory ? m_memory.value({origin, user}) : readSecret(origin, user); },
        [this, done](const QString &text) { answer(this, done, text); });
}

void Vault::save(const QString &origin, const QString &user, const QString &password, const QJSValue &done)
{
    run([this, origin, user, password, memory = m_memoryOnly]() -> QString {
        if (!memory)
            return writeSecret(origin, user, password);
        m_memory[{origin, user}] = password;
        return {};
    }, [this, done](const QString &error) {
        touch();
        answer(this, done, error);
    });
}

void Vault::addMissing(const QList<Importer::Login> &logins, std::function<void(int, int)> done)
{
    run([this, logins, memory = m_memoryOnly] {
        std::pair<int, int> count{0, 0};
        for (const auto &l : logins) {
            const bool there = !(memory ? m_memory.value({l.origin, l.user}) : readSecret(l.origin, l.user)).isEmpty();
            if (there)
                ++count.second;
            else if (memory)
                m_memory[{l.origin, l.user}] = l.password, ++count.first;
            else if (writeSecret(l.origin, l.user, l.password).isEmpty())
                ++count.first;
        }
        return count;
    }, [this, done = std::move(done)](std::pair<int, int> count) {
        touch();
        done(count.first, count.second);
    });
}

QByteArray Vault::secretOfBrowser(const QString &application)
{
    QByteArray out;
#ifdef AETHER_HAS_LIBSECRET
    static const SecretSchema any = {"chrome_libsecret_os_crypt_password_v2", SECRET_SCHEMA_DONT_MATCH_NAME,
                                     {{"application", SECRET_SCHEMA_ATTRIBUTE_STRING}},
                                     0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    for (const QByteArray &name : {application.toUtf8(), QByteArray("chrome"), QByteArray("chromium")}) {
        GError *error = nullptr;
        gchar *text = secret_password_lookup_sync(&any, nullptr, &error, "application", name.constData(), nullptr);
        g_clear_error(&error);
        out = QByteArray(text);
        secret_password_free(text);
        if (!out.isEmpty())
            break;
    }
#else
    Q_UNUSED(application)
#endif
    return out;
}

void Vault::remove(const QString &origin, const QString &user)
{
    run([this, origin, user, memory = m_memoryOnly] {
        if (memory)
            m_memory.remove({origin, user});
        else
            eraseSecret(origin, user);
        return true;
    }, [this](bool) { touch(); });
}

void Vault::saveKey(const QString &service, const QString &key, const QJSValue &done)
{
    if (key.isEmpty()) {
        remove(kService + service, {});
        answer(this, done, QString());
    } else {
        save(kService + service, {}, key, done);
    }
}

void Vault::key(const QString &service, QObject *context, std::function<void(const QString &)> done)
{
    run([this, service, memory = m_memoryOnly] { return memory ? m_memory.value({kService + service, {}}) : readSecret(kService + service, {}); },
        [context = QPointer(context), done = std::move(done)](const QString &text) { if (context) done(text); });
}

void Vault::hasKey(const QString &service, const QJSValue &done)
{
    key(service, this, [this, done](const QString &text) { answer(this, done, !text.isEmpty()); });
}

void Vault::saveDetails(const QVariantMap &details, const QJSValue &done)
{
    QJsonObject filled;
    for (auto it = details.cbegin(); it != details.cend(); ++it)
        if (const QString text = it.value().toString().trimmed(); !text.isEmpty())
            filled[it.key()] = text;
    saveKey(u"details"_s, filled.isEmpty() ? QString() : QString::fromUtf8(QJsonDocument(filled).toJson(QJsonDocument::Compact)), done);
}

void Vault::details(const QJSValue &done)
{
    key(u"details"_s, this, [this, done](const QString &text) {
        answer(this, done, QJsonDocument::fromJson(text.toUtf8()).object().toVariantMap());
    });
}
