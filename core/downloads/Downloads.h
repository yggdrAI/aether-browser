// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QPointer>
#include <QUrl>

class Database;
class Settings;
class QWebEngineDownloadRequest;

// All downloads, running and finished.
//
// Files that can run programs, or that came over an unencrypted connection,
// are saved under a harmless name ending in ".unconfirmed" until the user
// decides to keep them. Nothing is ever opened by itself.
class Downloads : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int active READ active NOTIFY activeChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged) // of all running ones, 0..1
    Q_PROPERTY(int count READ countItems NOTIFY activeChanged)
public:
    enum Role { IdRole = Qt::UserRole, NameRole, UrlRole, PathRole, StateRole, ReceivedRole, TotalRole,
                SpeedRole, WarningRole, ErrorRole, TimeRole, ExistsRole };

    Downloads(Database *db, Settings *settings, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_items.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int active() const;
    int countItems() const { return int(m_items.size()); }
    double progress() const;

    void start(QWebEngineDownloadRequest *request, QObject *view, bool isPrivate);
    Q_INVOKABLE bool isDownloading(QObject *view) const;
    Q_INVOKABLE void pause(int id);
    Q_INVOKABLE void resume(int id);
    Q_INVOKABLE void cancel(int id);
    Q_INVOKABLE void keep(int id);    // confirm an unsafe file
    Q_INVOKABLE void discard(int id); // delete an unsafe file
    Q_INVOKABLE void open(int id) const;
    Q_INVOKABLE void showInFolder(int id) const;
    Q_INVOKABLE void removeEntry(int id); // the file stays
    Q_INVOKABLE void clearFinished();

    static bool isRisky(const QString &fileName);
    static QString safeName(const QString &suggested);
    static QString freeName(const QString &dir, const QString &name);

Q_SIGNALS:
    void activeChanged();
    void progressChanged();
    void started(const QString &name);
    void finished(int id, const QString &name, const QString &state);

private:
    struct Item {
        int id = 0;
        QUrl url;
        QString path;   // where the file ends up once it is kept
        QString state;  // running | paused | unconfirmed | done | failed | cancelled
        QString warning, error;
        qint64 received = 0, total = 0;
        double speed = 0;
        QDateTime time;
        bool isPrivate = false;
        QPointer<QWebEngineDownloadRequest> request;
        QPointer<QObject> view;
        qint64 markBytes = 0, markTime = 0;
        QString diskPath() const;
    };
    int rowOf(int id) const;
    void touch(int row);
    void progressed(int id);
    void stateChanged(int id);
    void store(const Item &item);
    Database *m_db;
    Settings *m_settings;
    QList<Item> m_items;
    int m_nextId = 1;
};
