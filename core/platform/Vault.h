// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "../browser/Importer.h"

#include <QJSValue>
#include <QMap>
#include <QObject>
#include <QPair>
#include <QVariantMap>

#include <functional>

// Passwords and keys, kept by the desktop's secret store (KWallet, GNOME
// Keyring) and never in a file of AETHER. The store may ask the user to unlock
// it, so every call runs in the background and answers through a function.
class Vault : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
public:
    explicit Vault(QObject *parent = nullptr);
    static bool available();
    int revision() const { return m_revision; }
    void keepInMemory() { m_memoryOnly = true; } // for tests

    // done([{origin, user}]); an empty origin asks for all of them.
    Q_INVOKABLE void logins(const QString &origin, const QJSValue &done);
    Q_INVOKABLE void password(const QString &origin, const QString &user, const QJSValue &done); // done(text)
    Q_INVOKABLE void save(const QString &origin, const QString &user, const QString &password, const QJSValue &done); // done(error)
    Q_INVOKABLE void remove(const QString &origin, const QString &user);
    // Those that are not there yet; a password that is already kept stays. done(added, kept)
    void addMissing(const QList<Importer::Login> &logins, std::function<void(int, int)> done);
    // The word a Chromium browser seals its own passwords with. Runs on any thread.
    static QByteArray secretOfBrowser(const QString &application);

    // Keys of services AETHER itself talks to, kept apart from logins.
    Q_INVOKABLE void saveKey(const QString &service, const QString &key, const QJSValue &done);
    void key(const QString &service, QObject *context, std::function<void(const QString &)> done);
    Q_INVOKABLE void hasKey(const QString &service, const QJSValue &done);

    // Name, address and so on, for filling in forms: {email, city, ...}.
    Q_INVOKABLE void saveDetails(const QVariantMap &details, const QJSValue &done);
    Q_INVOKABLE void details(const QJSValue &done);

Q_SIGNALS:
    void changed();

private:
    template <typename Work, typename Done> void run(Work work, Done done);
    void touch() { ++m_revision; Q_EMIT changed(); }
    bool m_memoryOnly = false;
    int m_revision = 0;
    QMap<QPair<QString, QString>, QString> m_memory;
};
