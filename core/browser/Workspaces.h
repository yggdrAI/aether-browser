// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QAbstractListModel>

class Database;

// The browsing spaces. A workspace groups tabs and bookmarks and has its own
// accent and shield level. It is NOT a security boundary by itself: cookies
// and storage are separated by the profile it uses.
class Workspaces : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int count READ rowCountProperty NOTIFY changed)
public:
    struct Workspace {
        QString id, name, icon, accent, profile, shield;
    };
    enum Role { IdRole = Qt::UserRole, NameRole, IconRole, AccentRole, ProfileRole, ShieldRole };

    // Profiles starting with '@' keep everything in memory only.
    static bool isEphemeral(const QString &profile) { return profile.startsWith(u'@'); }

    explicit Workspaces(Database *db, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_items.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int revision() const { return m_revision; }
    int rowCountProperty() const { return int(m_items.size()); }

    Q_INVOKABLE QVariantMap get(const QString &id) const;
    Q_INVOKABLE QString idAt(int index) const { return m_items.value(index).id; }
    Q_INVOKABLE QString create(const QString &name, const QString &icon, const QString &accent,
                               const QString &profile);
    Q_INVOKABLE bool set(const QString &id, const QString &field, const QString &value);
    Q_INVOKABLE bool remove(const QString &id); // the last one stays
    QString findByName(const QString &name) const;
    bool usesProfile(const QString &profile) const;

Q_SIGNALS:
    void changed();
    void removed(const QString &id);

private:
    void bump() { ++m_revision; Q_EMIT changed(); }
    int rowOf(const QString &id) const;
    void save(int row);
    Database *m_db;
    QList<Workspace> m_items;
    int m_revision = 0;
};
