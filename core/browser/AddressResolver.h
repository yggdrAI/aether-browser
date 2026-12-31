// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>

class Settings;

// Turns what is typed into the address bar into a URL, or into a search.
class AddressResolver : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList engines READ engines NOTIFY enginesChanged)
    Q_PROPERTY(QString engineName READ engineName NOTIFY enginesChanged)
public:
    explicit AddressResolver(Settings *settings, QObject *parent = nullptr);

    Q_INVOKABLE QUrl resolve(const QString &input, const QString &engine = {}) const; // the engine for plain words
    // The address the input stands for; empty if it is a search.
    Q_INVOKABLE QUrl asAddress(const QString &input) const;
    Q_INVOKABLE QUrl searchUrl(const QString &terms, const QString &engineId = {}) const;
    // Text for the address bar while it is not being edited.
    Q_INVOKABLE QString display(const QUrl &url) const;

    QVariantList engines() const;
    QString engineName() const;
    // Returns an error text, or an empty string on success.
    Q_INVOKABLE QString addEngine(const QString &name, const QString &keyword, const QString &url);
    Q_INVOKABLE void removeEngine(const QString &id);

Q_SIGNALS:
    void enginesChanged();

private:
    QVariantMap engine(const QString &id) const;
    Settings *m_settings;
};
