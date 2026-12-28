// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QAbstractListModel>
#include <QJsonObject>
#include <QSortFilterProxyModel>
#include <QUrl>

// The tabs of one window, across all of its workspaces, in display order.
// Holds state only; the web views live in QML and report back through set().
class TabModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString workspace READ workspace WRITE setWorkspace NOTIFY currentChanged)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QStringList foldedGroups READ foldedGroups NOTIFY groupsChanged) // "workspace/name"
    Q_PROPERTY(int closedCount READ closedCount NOTIFY countChanged)
public:
    enum Role {
        IdRole = Qt::UserRole, // tabId
        UrlRole,
        TitleRole,
        IconRole,
        WorkspaceRole,
        ProfileRole,
        PinnedRole,     // kept at the top
        ProtectedRole,  // never suspended
        LoadingRole,
        ProgressRole,
        AudibleRole,
        MutedRole,
        StateRole,      // unloaded | active | frozen | discarded | crashed
        LastActiveRole, // ms since epoch
        GroupRole,      // name of its group, or empty
        TrailRole,      // {back, forward}: pages of earlier views, [{url, title}]
        WholeTrailRole, // the trail with the steps of the present view, for the session
        LastRole
    };

    explicit TabModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_tabs.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString workspace() const { return m_workspace; }
    void setWorkspace(const QString &id);
    int current() const { return m_current.value(m_workspace, 0); }
    Q_INVOKABLE void setCurrent(int id);
    int count() const { return int(m_tabs.size()); }
    int closedCount() const { return int(m_closed.size()); }

    // Adds a tab to a workspace (the active one by default) and returns its id.
    // With `after`, it goes behind that tab instead of to the end.
    Q_INVOKABLE int add(const QUrl &url, const QString &profile, bool activate = true, int after = 0,
                        const QString &workspace = {});
    Q_INVOKABLE void close(int id);
    Q_INVOKABLE void closeOthers(int id);
    Q_INVOKABLE void closeWorkspace(const QString &workspace);
    Q_INVOKABLE int reopenClosed();
    Q_INVOKABLE int duplicate(int id);
    // Moves a tab to a position among the tabs of its workspace.
    Q_INVOKABLE void move(int id, int position);
    Q_INVOKABLE void moveToWorkspace(int id, const QString &workspace, const QString &profile);
    // Groups are neighbours that share a name within a workspace.
    Q_INVOKABLE void setGroup(int id, const QString &name); // empty takes it out
    Q_INVOKABLE void settleGroup(int id);                   // after a tab was dragged
    Q_INVOKABLE void renameGroup(const QString &from, const QString &to);
    Q_INVOKABLE void closeGroup(const QString &name);
    Q_INVOKABLE void foldGroup(const QString &name, bool fold);
    Q_INVOKABLE QStringList groups() const; // of the active workspace
    QStringList foldedGroups() const { return m_folded; }
    Q_INVOKABLE void step(int delta);          // next / previous, wraps round
    Q_INVOKABLE void activateAt(int position); // -1 is the last one
    Q_INVOKABLE void set(int id, const QString &role, const QVariant &value);
    Q_INVOKABLE QVariant get(int id, const QString &role) const;
    Q_INVOKABLE int countIn(const QString &workspace) const;
    Q_INVOKABLE QList<int> idsIn(const QString &workspace) const;
    Q_INVOKABLE QVariantList search(const QString &text) const;
    void setRemembersClosed(bool on) { m_remembersClosed = on; }

    QJsonObject save(const std::function<bool(const QString &)> &keepWorkspace) const;
    void restore(const QJsonObject &data);

Q_SIGNALS:
    void currentChanged();
    void countChanged();
    void groupsChanged();
    void changed(); // something worth saving to the session
    void workspaceEmptied(const QString &workspace);

private:
    struct Tab {
        QVariant values[LastRole - IdRole];
        QVariant &operator[](int role) { return values[role - IdRole]; }
        const QVariant &operator[](int role) const { return values[role - IdRole]; }
        int id() const { return values[0].toInt(); }
        QString workspace() const { return (*this)[WorkspaceRole].toString(); }
        QVariantMap trail() const
        {
            const QVariantMap whole = (*this)[WholeTrailRole].toMap();
            return whole.isEmpty() ? (*this)[TrailRole].toMap() : whole;
        }
    };
    int rowOf(int id) const;
    int rowAt(const QString &workspace, int position) const;
    Tab make(const QUrl &url, const QString &workspace, const QString &profile);
    void insertAt(int row, const Tab &tab);

    QList<Tab> m_tabs;
    QHash<QString, int> m_current;
    QList<QPair<int, Tab>> m_closed;
    QStringList m_folded;
    QString m_workspace;
    int m_nextId = 1;
    bool m_remembersClosed = true;
};

// The tabs of a single workspace, for the sidebar.
class WorkspaceTabs : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QString workspace MEMBER m_workspace WRITE setWorkspace NOTIFY workspaceChanged)
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setWorkspace(const QString &id);
Q_SIGNALS:
    void workspaceChanged();
protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
private:
    QString m_workspace;
};
