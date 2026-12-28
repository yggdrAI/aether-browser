// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "TabModel.h"

#include <QDateTime>
#include <QJSValue>
#include <QJsonArray>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
constexpr int kMaxClosed = 25;

bool isNewTab(const QUrl &url)
{
    return url.isEmpty() || url == QUrl(u"aether://newtab"_s) || url == QUrl(u"about:blank"_s);
}
}

TabModel::TabModel(QObject *parent) : QAbstractListModel(parent) {}

QHash<int, QByteArray> TabModel::roleNames() const
{
    static const QHash<int, QByteArray> names = {
        {IdRole, "tabId"}, {UrlRole, "url"}, {TitleRole, "title"}, {IconRole, "icon"},
        {WorkspaceRole, "workspace"}, {ProfileRole, "profile"}, {PinnedRole, "pinned"},
        {ProtectedRole, "protectedTab"}, {LoadingRole, "loading"}, {ProgressRole, "progress"},
        {AudibleRole, "audible"}, {MutedRole, "muted"}, {StateRole, "state"}, {LastActiveRole, "lastActive"},
        {GroupRole, "group"}, {TrailRole, "trail"}, {WholeTrailRole, "wholeTrail"}};
    return names;
}

QVariant TabModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_tabs.size() || role < IdRole || role >= LastRole)
        return {};
    return m_tabs[index.row()][role];
}

int TabModel::rowOf(int id) const
{
    for (int i = 0; i < m_tabs.size(); ++i)
        if (m_tabs[i].id() == id)
            return i;
    return -1;
}

// Row of the n-th tab of a workspace; one past its last tab if there are fewer.
int TabModel::rowAt(const QString &workspace, int position) const
{
    int seen = 0, end = int(m_tabs.size());
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs[i].workspace() != workspace)
            continue;
        if (seen++ == position)
            return i;
        end = i + 1;
    }
    return end;
}

TabModel::Tab TabModel::make(const QUrl &url, const QString &workspace, const QString &profile)
{
    Tab t;
    t[IdRole] = m_nextId++;
    t[UrlRole] = url.isEmpty() ? QUrl(u"aether://newtab"_s) : url;
    t[TitleRole] = QString();
    t[IconRole] = QUrl();
    t[WorkspaceRole] = workspace;
    t[ProfileRole] = profile;
    t[PinnedRole] = false;
    t[ProtectedRole] = false;
    t[LoadingRole] = false;
    t[ProgressRole] = 0;
    t[AudibleRole] = false;
    t[MutedRole] = false;
    t[StateRole] = u"unloaded"_s;
    t[LastActiveRole] = QDateTime::currentMSecsSinceEpoch();
    t[GroupRole] = QString();
    t[TrailRole] = QVariantMap();
    t[WholeTrailRole] = QVariantMap();
    return t;
}

void TabModel::insertAt(int row, const Tab &tab)
{
    beginInsertRows({}, row, row);
    m_tabs.insert(row, tab);
    endInsertRows();
    Q_EMIT countChanged();
    Q_EMIT changed();
}

int TabModel::add(const QUrl &url, const QString &profile, bool activate, int after, const QString &workspace)
{
    const QString ws = workspace.isEmpty() ? m_workspace : workspace;
    Tab tab = make(url, ws, profile);
    int row = rowAt(ws, INT_MAX);
    if (const int a = rowOf(after); a >= 0 && m_tabs[a].workspace() == ws && !m_tabs[a][PinnedRole].toBool()) {
        row = a + 1;
        tab[GroupRole] = m_tabs[a][GroupRole]; // what a page opens stays with it
    }
    insertAt(row, tab);
    if (activate || !m_current.contains(ws)) {
        m_current[ws] = tab.id();
        if (ws == m_workspace)
            Q_EMIT currentChanged();
    }
    return tab.id();
}

void TabModel::setWorkspace(const QString &id)
{
    if (id == m_workspace)
        return;
    m_workspace = id;
    Q_EMIT currentChanged();
    Q_EMIT changed();
}

void TabModel::setCurrent(int id)
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    const QString ws = m_tabs[row].workspace();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (const int old = current(); old && old != id)
        set(old, u"lastActive"_s, now);
    set(id, u"lastActive"_s, now);
    if (m_current.value(ws) == id && ws == m_workspace)
        return;
    m_current[ws] = id;
    m_workspace = ws;
    Q_EMIT currentChanged();
    Q_EMIT changed();
}

void TabModel::close(int id)
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    const Tab tab = m_tabs[row];
    const QString ws = tab.workspace();
    const QList<int> siblings = idsIn(ws);
    const int position = int(siblings.indexOf(id));

    // Pick the neighbour first, so a view never shows a dead tab in between.
    const bool wasCurrent = m_current.value(ws) == id;
    if (wasCurrent) {
        if (siblings.size() > 1)
            m_current[ws] = siblings.at(position + 1 < siblings.size() ? position + 1 : position - 1);
        else
            m_current.remove(ws);
        if (ws == m_workspace)
            Q_EMIT currentChanged();
    }
    beginRemoveRows({}, row, row);
    m_tabs.removeAt(row);
    endRemoveRows();
    if (m_remembersClosed && !isNewTab(tab[UrlRole].toUrl())) {
        m_closed.append({position, tab});
        if (m_closed.size() > kMaxClosed)
            m_closed.removeFirst();
    }
    Q_EMIT countChanged();
    Q_EMIT changed();
    if (siblings.size() == 1)
        Q_EMIT workspaceEmptied(ws);
}

void TabModel::closeOthers(int id)
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    setCurrent(id);
    for (int other : idsIn(m_tabs[row].workspace()))
        if (other != id && !get(other, u"pinned"_s).toBool())
            close(other);
}

void TabModel::closeWorkspace(const QString &workspace)
{
    m_current.remove(workspace);
    for (int i = int(m_tabs.size()) - 1; i >= 0; --i) {
        if (m_tabs[i].workspace() != workspace)
            continue;
        beginRemoveRows({}, i, i);
        m_tabs.removeAt(i);
        endRemoveRows();
    }
    m_closed.removeIf([&](const auto &c) { return c.second.workspace() == workspace; });
    Q_EMIT countChanged();
    Q_EMIT changed();
}

int TabModel::reopenClosed()
{
    if (m_closed.isEmpty())
        return 0;
    auto [position, tab] = m_closed.takeLast();
    tab[IdRole] = m_nextId++;
    tab[StateRole] = u"unloaded"_s;
    tab[LoadingRole] = false;
    tab[AudibleRole] = false;
    tab[IconRole] = QUrl();
    tab[TrailRole] = tab.trail();
    tab[WholeTrailRole] = QVariantMap();
    insertAt(rowAt(tab.workspace(), position), tab);
    setCurrent(tab.id());
    return tab.id();
}

int TabModel::duplicate(int id)
{
    const int row = rowOf(id);
    if (row < 0)
        return 0;
    const Tab src = m_tabs[row];
    const int copy = add(src[UrlRole].toUrl(), src[ProfileRole].toString(), true, id, src.workspace());
    set(copy, u"title"_s, src[TitleRole]);
    set(copy, u"trail"_s, src.trail());
    return copy;
}

void TabModel::move(int id, int position)
{
    const int from = rowOf(id);
    if (from < 0)
        return;
    const QString ws = m_tabs[from].workspace();
    const QList<int> siblings = idsIn(ws);
    int pinned = 0;
    for (int s : siblings)
        pinned += get(s, u"pinned"_s).toBool();
    const bool isPinned = m_tabs[from][PinnedRole].toBool();
    position = isPinned ? qBound(0, position, pinned - 1) : qBound(pinned, position, int(siblings.size()) - 1);
    const int to = rowOf(siblings.at(position));
    if (to == from)
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tabs.move(from, to);
    endMoveRows();
    Q_EMIT changed();
}

void TabModel::moveToWorkspace(int id, const QString &workspace, const QString &profile)
{
    const int row = rowOf(id);
    if (row < 0 || m_tabs[row].workspace() == workspace)
        return;
    // A new tab instead of a changed one: its web view belongs to a profile.
    const Tab src = m_tabs[row];
    const int copy = add(src[UrlRole].toUrl(), profile, false, 0, workspace);
    set(copy, u"title"_s, src[TitleRole]);
    m_current[workspace] = copy;
    const bool remembers = std::exchange(m_remembersClosed, false);
    close(id);
    m_remembersClosed = remembers;
}

void TabModel::setGroup(int id, const QString &wanted)
{
    const int row = rowOf(id);
    const QString name = wanted.simplified();
    if (row < 0 || m_tabs[row][GroupRole].toString() == name)
        return;
    const QString old = m_tabs[row][GroupRole].toString();
    if (!name.isEmpty())
        set(id, u"pinned"_s, false);
    const QList<int> ids = idsIn(m_tabs[row].workspace());
    const int at = int(ids.indexOf(id));
    int last = -1; // last other tab of the group it joins, or of the one it leaves
    for (int i = 0; i < ids.size(); ++i)
        if (i != at && get(ids[i], u"group"_s).toString() == (name.isEmpty() ? old : name))
            last = i;
    set(id, u"group"_s, name);
    if (last >= 0)
        move(id, last > at ? last : last + 1);
}

void TabModel::settleGroup(int id)
{
    const int row = rowOf(id);
    if (row < 0 || m_tabs[row][PinnedRole].toBool())
        return;
    const QList<int> ids = idsIn(m_tabs[row].workspace());
    const int at = int(ids.indexOf(id));
    const QString own = get(id, u"group"_s).toString();
    const QString above = at > 0 ? get(ids[at - 1], u"group"_s).toString() : QString();
    const QString below = at + 1 < ids.size() ? get(ids[at + 1], u"group"_s).toString() : QString();
    if (above == below)
        set(id, u"group"_s, above); // dropped inside a group, or outside of all
    else if (!own.isEmpty() && own != above && own != below) {
        const bool alone = std::none_of(ids.begin(), ids.end(), [&](int i) { return i != id && get(i, u"group"_s).toString() == own; });
        if (!alone)
            set(id, u"group"_s, QString());
    }
}

void TabModel::renameGroup(const QString &from, const QString &to)
{
    const QString name = to.simplified();
    if (name.isEmpty() || name == from || groups().contains(name))
        return;
    foldGroup(from, false);
    for (int id : idsIn(m_workspace))
        if (get(id, u"group"_s).toString() == from)
            set(id, u"group"_s, name);
}

void TabModel::closeGroup(const QString &name)
{
    for (int id : idsIn(m_workspace))
        if (!name.isEmpty() && get(id, u"group"_s).toString() == name)
            close(id);
}

void TabModel::foldGroup(const QString &name, bool fold)
{
    const QString key = m_workspace + u'/' + name;
    if (fold == m_folded.contains(key))
        return;
    if (fold)
        m_folded.append(key);
    else
        m_folded.removeAll(key);
    Q_EMIT groupsChanged();
    Q_EMIT changed();
}

QStringList TabModel::groups() const
{
    QStringList out;
    for (const Tab &t : m_tabs)
        if (const QString g = t[GroupRole].toString(); t.workspace() == m_workspace && !g.isEmpty() && !out.contains(g))
            out.append(g);
    return out;
}

void TabModel::step(int delta)
{
    const QList<int> ids = idsIn(m_workspace);
    if (ids.size() < 2)
        return;
    const int n = int(ids.size());
    setCurrent(ids.at(((ids.indexOf(current()) + delta) % n + n) % n));
}

void TabModel::activateAt(int position)
{
    const QList<int> ids = idsIn(m_workspace);
    if (position < 0)
        position = int(ids.size()) - 1;
    if (position >= 0 && position < ids.size())
        setCurrent(ids.at(position));
}

void TabModel::set(int id, const QString &name, const QVariant &given)
{
    // Lists and objects arrive from QML as script values.
    const QVariant value = given.metaType() == QMetaType::fromType<QJSValue>() ? given.value<QJSValue>().toVariant() : given;
    const int row = rowOf(id);
    const int role = roleNames().key(name.toLatin1(), -1);
    if (row < 0 || role < 0 || m_tabs[row][role] == value)
        return;
    m_tabs[row][role] = value;
    Q_EMIT dataChanged(index(row), index(row), {role});
    if (role == PinnedRole) {
        // Pinned tabs stay together at the top.
        const QList<int> ids = idsIn(m_tabs[row].workspace());
        int pinned = 0;
        for (int i : ids)
            pinned += get(i, u"pinned"_s).toBool();
        move(id, value.toBool() ? pinned - 1 : pinned);
    }
    if (role == GroupRole)
        Q_EMIT groupsChanged();
    if (role == UrlRole || role == TitleRole || role == GroupRole || role == TrailRole || role == WholeTrailRole || role == PinnedRole || role == ProtectedRole)
        Q_EMIT changed();
}

QVariant TabModel::get(int id, const QString &name) const
{
    const int row = rowOf(id);
    const int role = roleNames().key(name.toLatin1(), -1);
    return row < 0 || role < 0 ? QVariant() : m_tabs[row][role];
}

int TabModel::countIn(const QString &workspace) const { return int(idsIn(workspace).size()); }

QList<int> TabModel::idsIn(const QString &workspace) const
{
    QList<int> out;
    for (const Tab &t : m_tabs)
        if (t.workspace() == workspace)
            out.append(t.id());
    return out;
}

QVariantList TabModel::search(const QString &text) const
{
    QVariantList out;
    for (const Tab &t : m_tabs) {
        const QString url = t[UrlRole].toUrl().toString();
        if (t.id() == current() || url.startsWith(u"aether:"))
            continue;
        if (t[TitleRole].toString().contains(text, Qt::CaseInsensitive) || url.contains(text, Qt::CaseInsensitive))
            out.append(QVariantMap{{u"kind"_s, u"tab"_s}, {u"title"_s, t[TitleRole]}, {u"url"_s, url},
                                   {u"tabId"_s, t.id()}});
        if (out.size() == 3)
            break;
    }
    return out;
}

QJsonObject TabModel::save(const std::function<bool(const QString &)> &keep) const
{
    QJsonArray tabs;
    for (const Tab &t : m_tabs) {
        if (!keep(t.workspace()))
            continue;
        QJsonObject o{{u"url"_s, t[UrlRole].toUrl().toString()}, {u"title"_s, t[TitleRole].toString()},
                      {u"workspace"_s, t.workspace()}, {u"profile"_s, t[ProfileRole].toString()}};
        if (t[PinnedRole].toBool())
            o[u"pinned"_s] = true;
        if (t[ProtectedRole].toBool())
            o[u"protected"_s] = true;
        if (const QString g = t[GroupRole].toString(); !g.isEmpty())
            o[u"group"_s] = g;
        if (const QVariantMap trail = t.trail(); !trail.isEmpty())
            o[u"trail"_s] = QJsonObject::fromVariantMap(trail);
        if (m_current.value(t.workspace()) == t.id())
            o[u"current"_s] = true;
        tabs.append(o);
    }
    return {{u"workspace"_s, m_workspace}, {u"tabs"_s, tabs}, {u"folded"_s, QJsonArray::fromStringList(m_folded)}};
}

void TabModel::restore(const QJsonObject &data)
{
    for (const QJsonValue &v : data[u"tabs"_s].toArray()) {
        const QJsonObject o = v.toObject();
        Tab t = make(QUrl(o[u"url"_s].toString()), o[u"workspace"_s].toString(), o[u"profile"_s].toString());
        t[TitleRole] = o[u"title"_s].toString();
        t[PinnedRole] = o[u"pinned"_s].toBool();
        t[ProtectedRole] = o[u"protected"_s].toBool();
        t[GroupRole] = o[u"group"_s].toString();
        t[TrailRole] = o[u"trail"_s].toObject().toVariantMap();
        insertAt(int(m_tabs.size()), t);
        if (o[u"current"_s].toBool() || !m_current.contains(t.workspace()))
            m_current[t.workspace()] = t.id();
    }
    for (const QJsonValue &v : data[u"folded"_s].toArray())
        m_folded.append(v.toString());
    if (const QString ws = data[u"workspace"_s].toString(); !ws.isEmpty())
        m_workspace = ws;
    Q_EMIT currentChanged();
}

void WorkspaceTabs::setWorkspace(const QString &id)
{
    if (id == m_workspace)
        return;
    beginFilterChange();
    m_workspace = id;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
    Q_EMIT workspaceChanged();
}

bool WorkspaceTabs::filterAcceptsRow(int row, const QModelIndex &parent) const
{
    return sourceModel()->index(row, 0, parent).data(TabModel::WorkspaceRole).toString() == m_workspace;
}
