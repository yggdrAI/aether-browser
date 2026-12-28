// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>

class Database;
class Settings;

// History, bookmarks, per-site zoom and the suggestions made from them.
// Everything stays on this computer; suggestions never leave it either.
class Library : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int historyRevision READ historyRevision NOTIFY historyChanged)
    Q_PROPERTY(int readingRevision MEMBER m_readingRevision NOTIFY readingChanged)
    Q_PROPERTY(int bookmarksRevision READ bookmarksRevision NOTIFY bookmarksChanged)
public:
    Library(Database *db, Settings *settings, QObject *parent = nullptr);
    int historyRevision() const { return m_historyRevision; }
    int bookmarksRevision() const { return m_bookmarksRevision; }

    Q_INVOKABLE void visit(const QUrl &url, const QString &title);
    Q_INVOKABLE void retitle(const QUrl &url, const QString &title);
    Q_INVOKABLE QVariantList history(const QString &search, int limit, int offset = 0) const;
    Q_INVOKABLE QVariantList topSites(int limit) const;
    Q_INVOKABLE void forget(const QString &url);
    // Removes everything visited in the last `hours`; 0 means all of it.
    Q_INVOKABLE void clearHistory(int hours);
    void expireHistory();

    Q_INVOKABLE bool isBookmarked(const QUrl &url, const QString &workspace) const;
    Q_INVOKABLE void addBookmark(const QUrl &url, const QString &title, const QString &workspace);
    Q_INVOKABLE void removeBookmark(const QUrl &url, const QString &workspace);
    Q_INVOKABLE void editBookmark(int id, const QString &title, const QString &url);
    // All workspaces if `workspace` is empty.
    Q_INVOKABLE QVariantList bookmarks(const QString &workspace, const QString &search = {}) const;
    // Netscape bookmark file, the format every browser reads and writes.
    // Returns the number of bookmarks, or -1 if the file could not be used.
    Q_INVOKABLE int importBookmarks(const QUrl &file, const QString &workspace);
    Q_INVOKABLE int exportBookmarks(const QUrl &file) const;

    // From another browser: [{url, title, visits, time (ms)}]. Returns how many were new.
    int addBookmarks(const QVariantList &entries, const QString &workspace);
    int addHistory(const QVariantList &entries);

    // Pages kept for later; not tied to a workspace.
    Q_INVOKABLE QVariantList reading() const; // [{url, title, host, done}], unread first
    Q_INVOKABLE bool isInReading(const QUrl &url) const;
    Q_INVOKABLE void addReading(const QUrl &url, const QString &title);
    Q_INVOKABLE void setReadingDone(const QString &url, bool done);
    Q_INVOKABLE void removeReading(const QString &url);
    Q_INVOKABLE QVariantList suggest(const QString &text, const QString &workspace, int limit = 6) const;

    Q_INVOKABLE double zoomFor(const QUrl &url) const;
    Q_INVOKABLE void setZoom(const QUrl &url, double factor);

    static bool isRecordable(const QUrl &url);

    bool knowsDomain(const QString &domain) const; // visited and not forgotten

Q_SIGNALS:
    void readingChanged();
    void historyChanged();
    void bookmarksChanged();

private:
    int m_readingRevision = 0;
    void touchHistory() { ++m_historyRevision; Q_EMIT historyChanged(); }
    void touchBookmarks() { ++m_bookmarksRevision; Q_EMIT bookmarksChanged(); }
    Database *m_db;
    Settings *m_settings;
    int m_historyRevision = 0;
    int m_bookmarksRevision = 0;
};
