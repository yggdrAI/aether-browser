// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QJSValue>
#include <QNetworkCookie>
#include <QObject>
#include <QVariantList>

class Library;
class Profiles;
class Vault;

// Takes over bookmarks, history, passwords and cookies from other browsers. Their files are copied
// first and only the copies are read, so a running browser is not disturbed.
class Importer : public QObject
{
    Q_OBJECT
public:
    explicit Importer(Library *library, const QString &home, QObject *parent = nullptr);
    void connectTo(Vault *vault, Profiles *profiles) { m_vault = vault; m_profiles = profiles; }
    Q_INVOKABLE QVariantList sources() const; // [{id, name, passwords, cookies}]
    // Returns {bookmarks, history} with the number of new entries, or {error}.
    Q_INVOKABLE QVariantMap run(const QString &id, const QString &workspace, bool bookmarks, bool history);

    // Any of these, in the background: {bookmarks, history, passwords, cookies}. Answers
    // done({bookmarks, history, passwords, kept, cookies, unreadable, error}).
    Q_INVOKABLE void take(const QString &id, const QVariantMap &what, const QString &workspace, const QString &profile, const QJSValue &done);
    // The file every browser and password manager can export; done({passwords, kept, error}).
    Q_INVOKABLE void passwordsFromFile(const QUrl &file, const QJSValue &done);

    struct Login { QString origin, user, password; };
    static QList<Login> loginsInCsv(const QString &text, bool *understood = nullptr);
    // Chromium's way to keep secrets on Linux; `password` comes from the desktop's secret store.
    static QByteArray unlock(const QByteArray &sealed, const QByteArray &password, bool *ok);
    void setSecretForTests(const QByteArray &secret) { m_testSecret = secret; }

private:
    struct Source { QString id, name; bool firefox; QString secret; };
    struct Haul { QList<Login> logins; QList<QNetworkCookie> cookies; int unreadable = 0; QString error; };
    static Haul secretsOf(const Source &source, bool passwords, bool cookies, QByteArray key);
    void finish(const QJSValue &done, const QVariantMap &answer);
    QList<Source> find() const;
    Library *m_library;
    Vault *m_vault = nullptr;
    Profiles *m_profiles = nullptr;
    QString m_home;
    QByteArray m_testSecret;
};
