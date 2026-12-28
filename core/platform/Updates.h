// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>
#include <QVersionNumber>

class QNetworkReply;
class Settings;

// Looks for a newer release, checks it and leaves the file for the user to
// install. Nothing is installed by itself. A release is described by
// release.json, signed with Ed25519 in release.json.sig; both are made by
// scripts/release.py. Builds without an address and a key have no updates.
class Updates : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(QString notes READ notes NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QString file READ file NOTIFY changed)
public:
    enum State { Idle, Checking, Current, Found, Loading, Ready, Failed };
    Q_ENUM(State)

    struct Release {
        QVersionNumber version;
        QDateTime released, expires;
        QString notes, name;
        QByteArray sha256;
        qint64 size = 0;
        QString problem; // why it is refused; empty if it is good
    };
    // `key` is the raw 32-byte public key, `seen` the time of the newest release known so far.
    static Release read(const QByteArray &manifest, const QByteArray &signature, const QByteArray &key,
                        const QString &platform, const QDateTime &now, const QDateTime &seen);

    Updates(Settings *settings, const QString &directory, QObject *parent = nullptr);
    void configure(const QUrl &address, const QByteArray &key, const QString &platform);
    void startDaily();

    bool available() const { return m_address.isValid() && m_key.size() == 32; }
    State state() const { return m_state; }
    QString version() const { return m_release.version.toString(); }
    QString notes() const { return m_release.notes; }
    QString problem() const { return m_problem; }
    QString file() const { return m_state == Ready ? m_file : QString(); }

    Q_INVOKABLE void check();
    Q_INVOKABLE void load();

Q_SIGNALS:
    void changed();

private:
    void set(State state, const QString &problem = {});
    QNetworkReply *get(const QUrl &url, qint64 limit);

    Settings *m_settings;
    QString m_directory, m_platform, m_problem, m_file;
    QNetworkAccessManager m_network;
    QUrl m_address;
    QByteArray m_key;
    Release m_release;
    State m_state = Idle;
};
