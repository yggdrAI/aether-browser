// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "FilterEngine.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QTimer>

class Database;
class Settings;

// The subscribed filter lists and the user's own rules: downloads them, checks
// them, and compiles one engine per category on a worker thread.
//
// Lists are data, never instructions: they come over HTTPS only, "! Redirect:"
// lines are ignored, scriptlets are not supported, and a download that does
// not look like a filter list or suddenly lost most of its rules is refused
// while the previous copy stays in use.
class FilterLists : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY statusChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY statusChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY statusChanged)
    Q_PROPERTY(int ruleCount READ ruleCount NOTIFY statusChanged)
    Q_PROPERTY(QDateTime lastUpdate READ lastUpdate NOTIFY statusChanged)
    Q_PROPERTY(QString customRules READ customRules NOTIFY customRulesChanged)
public:
    enum Role { IdRole = Qt::UserRole, TitleRole, UrlRole, CategoryRole, EnabledRole, BuiltinRole,
                UpdatedRole, RulesRole, ErrorRole, UpdatingRole };

    FilterLists(Database *db, Settings *settings, const QString &dataDir, const QString &cacheDir,
                QObject *parent = nullptr);
    ~FilterLists() override;

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_lists.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool busy() const { return m_downloads > 0 || m_compiling; }
    bool ready() const { return !m_engines.isEmpty(); }
    int ruleCount() const;
    QDateTime lastUpdate() const;
    QString customRules() const { return m_customRules; }

    // "custom", "ads", "trackers", "social" -> compiled engine
    const QHash<QString, std::shared_ptr<FilterEngine>> &engines() const { return m_engines; }

    // Loads the compiled engines and starts the update timer.
    void start();
    int revision() const { return m_revision; }
    Q_INVOKABLE bool isEnabled(const QString &id) const;
    Q_INVOKABLE void updateAll();
    Q_INVOKABLE void setEnabled(const QString &id, bool enabled);
    // Both return an error text, or an empty string on success.
    Q_INVOKABLE QString addList(const QString &url, const QString &category);
    Q_INVOKABLE QString saveCustomRules(const QString &text);
    Q_INVOKABLE void removeList(const QString &id);
    Q_INVOKABLE void addCustomRule(const QString &rule);
    Q_INVOKABLE void removeCustomRule(const QString &rule);
    // [{line, text}] for every line that is not a valid rule
    Q_INVOKABLE QVariantList checkRules(const QString &text) const;

    // Error text if the download must not replace the current list.
    static QString refuse(const QByteArray &body, int previousRules, int *rules = nullptr);

Q_SIGNALS:
    void statusChanged();
    void enginesChanged();
    void customRulesChanged();
    void updateFailed(const QString &title, const QString &reason);

private:
    struct List {
        QString id, title, url, category;
        bool enabled = false, builtin = false, updating = false;
        QDateTime updated;
        int rules = 0;
        QString error;
    };
    int rowOf(const QString &id) const;
    QString filePath(const QString &id) const;
    void touch(int row);
    void store(int row);
    void download(int row);
    void updateDue();
    void finished(const QString &id, class QNetworkReply *reply);
    void recompile();

    Database *m_db;
    Settings *m_settings;
    QString m_dir, m_cacheDir, m_customRules;
    QList<List> m_lists;
    int m_revision = 0;
    QHash<QString, std::shared_ptr<FilterEngine>> m_engines;
    QNetworkAccessManager m_network;
    QTimer m_updateTimer, m_compileTimer;
    int m_downloads = 0;
    bool m_compiling = false, m_compileAgain = false;
};
