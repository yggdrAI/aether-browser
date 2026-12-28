// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Workspaces.h"

#include "../storage/Database.h"

#include <QUuid>

using namespace Qt::StringLiterals;

Workspaces::Workspaces(Database *db, QObject *parent) : QAbstractListModel(parent), m_db(db)
{
    QSqlQuery q = db->run(u"SELECT id, name, icon, accent, profile, shield FROM workspaces ORDER BY position"_s);
    while (q.next())
        m_items.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                        q.value(3).toString(), q.value(4).toString(), q.value(5).toString()});
    if (!m_items.isEmpty())
        return;
    m_items = {
        {u"personal"_s, u"Personal"_s, u"user"_s, u"#8b5cf6"_s, u"default"_s, u"default"_s},
        {u"development"_s, u"Development"_s, u"code"_s, u"#3b82f6"_s, u"default"_s, u"default"_s},
        {u"research"_s, u"Research"_s, u"book-open"_s, u"#06b6d4"_s, u"default"_s, u"default"_s},
        {u"entertainment"_s, u"Entertainment"_s, u"clapperboard"_s, u"#ec4899"_s, u"default"_s, u"default"_s},
        {u"temporary"_s, u"Temporary"_s, u"timer"_s, u"#f59e0b"_s, u"@temporary"_s, u"default"_s},
    };
    db->begin();
    for (int i = 0; i < m_items.size(); ++i)
        save(i);
    db->commit();
}

QHash<int, QByteArray> Workspaces::roleNames() const
{
    return {{IdRole, "workspaceId"}, {NameRole, "name"}, {IconRole, "iconName"},
            {AccentRole, "accent"}, {ProfileRole, "profile"}, {ShieldRole, "shield"}};
}

QVariant Workspaces::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return {};
    const Workspace &w = m_items[index.row()];
    switch (role) {
    case IdRole: return w.id;
    case NameRole: return w.name;
    case IconRole: return w.icon;
    case AccentRole: return w.accent;
    case ProfileRole: return w.profile;
    case ShieldRole: return w.shield;
    }
    return {};
}

int Workspaces::rowOf(const QString &id) const
{
    for (int i = 0; i < m_items.size(); ++i)
        if (m_items[i].id == id)
            return i;
    return -1;
}

QVariantMap Workspaces::get(const QString &id) const
{
    const int row = rowOf(id);
    if (row < 0)
        return {};
    const Workspace &w = m_items[row];
    return {{u"id"_s, w.id}, {u"name"_s, w.name}, {u"icon"_s, w.icon}, {u"accent"_s, w.accent},
            {u"profile"_s, w.profile}, {u"shield"_s, w.shield}, {u"ephemeral"_s, isEphemeral(w.profile)}};
}

void Workspaces::save(int row)
{
    const Workspace &w = m_items[row];
    m_db->run(u"INSERT OR REPLACE INTO workspaces(id, name, icon, accent, profile, shield, position)"
              " VALUES(?,?,?,?,?,?,?)"_s, {w.id, w.name, w.icon, w.accent, w.profile, w.shield, row});
}

QString Workspaces::create(const QString &name, const QString &icon, const QString &accent, const QString &profile)
{
    if (name.trimmed().isEmpty())
        return {};
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    beginInsertRows({}, int(m_items.size()), int(m_items.size()));
    m_items.append({id, name.trimmed(), icon, accent, profile, u"default"_s});
    endInsertRows();
    save(int(m_items.size()) - 1);
    bump();
    return id;
}

bool Workspaces::set(const QString &id, const QString &field, const QString &value)
{
    const int row = rowOf(id);
    if (row < 0)
        return false;
    Workspace &w = m_items[row];
    QString *slot = field == u"name" ? &w.name : field == u"icon" ? &w.icon : field == u"accent" ? &w.accent
                  : field == u"profile" ? &w.profile : field == u"shield" ? &w.shield : nullptr;
    if (!slot || value.trimmed().isEmpty() || *slot == value)
        return false;
    *slot = value.trimmed();
    save(row);
    Q_EMIT dataChanged(index(row), index(row));
    bump();
    return true;
}

bool Workspaces::remove(const QString &id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items.size() == 1)
        return false;
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    endRemoveRows();
    m_db->run(u"DELETE FROM workspaces WHERE id=?"_s, {id});
    m_db->run(u"DELETE FROM bookmarks WHERE workspace=?"_s, {id});
    bump();
    Q_EMIT removed(id);
    return true;
}

QString Workspaces::findByName(const QString &name) const
{
    for (const Workspace &w : m_items)
        if (w.name.compare(name, Qt::CaseInsensitive) == 0 || w.id == name)
            return w.id;
    return {};
}

bool Workspaces::usesProfile(const QString &profile) const
{
    return std::any_of(m_items.begin(), m_items.end(), [&](const Workspace &w) { return w.profile == profile; });
}
