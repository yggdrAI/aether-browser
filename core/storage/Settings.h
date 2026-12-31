// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QQmlPropertyMap>

class Database;

// All user preferences. QML binds to them by name (`Prefs.accent`) and writes
// them the same way; every change is stored at once. Only keys that have a
// default exist, so a misspelt key shows up as undefined instead of being kept.
class Settings : public QQmlPropertyMap
{
    Q_OBJECT
public:
    explicit Settings(Database *db, QObject *parent = nullptr);

    template <typename T> T get(const QString &key) const { return value(key).template value<T>(); }
    bool flag(const QString &key) const { return value(key).toBool(); }
    QString text(const QString &key) const { return value(key).toString(); }

    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    Q_INVOKABLE void reset(const QString &key);
    Q_INVOKABLE QVariant defaultValue(const QString &key) const { return defaults().value(key); }

    // The changed settings as a file, to carry a set-up elsewhere. Loading one
    // replaces all others; it returns how many were taken, or -1.
    Q_INVOKABLE bool saveTo(const QUrl &file) const;
    Q_INVOKABLE int loadFrom(const QUrl &file);

    static const QVariantMap &defaults();

Q_SIGNALS:
    void changed(const QString &key);

protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;

private:
    QVariant accept(const QString &key, const QVariant &input) const;
    void store(const QString &key, const QVariant &value);

    Database *m_db;
};
