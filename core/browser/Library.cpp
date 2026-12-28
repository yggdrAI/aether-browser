// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Library.h"

#include "../storage/Database.h"
#include "../storage/Settings.h"

#include <QDateTime>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTextDocumentFragment>

using namespace Qt::StringLiterals;

namespace {
QString like(QString text)
{
    text.replace(u'\\', u"\\\\"_s).replace(u'%', u"\\%"_s).replace(u'_', u"\\_"_s);
    return u'%' + text + u'%';
}

// History keeps no credentials that were part of an address.
QString key(const QUrl &url)
{
    return url.adjusted(QUrl::RemoveUserInfo).toString();
}
}

Library::Library(Database *db, Settings *settings, QObject *parent)
    : QObject(parent), m_db(db), m_settings(settings)
{
    expireHistory();
}

bool Library::isRecordable(const QUrl &url)
{
    const QString s = url.scheme();
    return s == u"https" || s == u"http" || s == u"file";
}

bool Library::knowsDomain(const QString &domain) const
{
    QSqlQuery q = m_db->run(u"SELECT 1 FROM history WHERE url LIKE ? OR url LIKE ? LIMIT 1"_s,
                            {u"%://"_s + domain + u"/%", u"%."_s + domain + u"/%"});
    return q.next();
}

void Library::visit(const QUrl &url, const QString &title)
{
    if (!isRecordable(url) || !m_settings->flag(u"saveHistory"_s))
        return;
    m_db->run(u"INSERT INTO history(url, title, last_visit) VALUES(?,?,?) ON CONFLICT(url) DO UPDATE SET"
              " visits=visits+1, last_visit=excluded.last_visit,"
              " title=CASE excluded.title WHEN '' THEN title ELSE excluded.title END"_s,
              {key(url), title.isNull() ? u""_s : title, QDateTime::currentMSecsSinceEpoch()});
    touchHistory();
}

void Library::retitle(const QUrl &url, const QString &title)
{
    if (!title.isEmpty() && m_settings->flag(u"saveHistory"_s))
        m_db->run(u"UPDATE history SET title=? WHERE url=?"_s, {title, key(url)});
}

QVariantList Library::history(const QString &search, int limit, int offset) const
{
    QVariantList out;
    const QString p = like(search);
    QSqlQuery q = m_db->run(u"SELECT url, title, visits, last_visit FROM history"
                            " WHERE url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\'"
                            " ORDER BY last_visit DESC LIMIT ? OFFSET ?"_s, {p, p, limit, offset});
    while (q.next())
        out.append(QVariantMap{{u"url"_s, q.value(0)}, {u"title"_s, q.value(1)}, {u"visits"_s, q.value(2)},
                               {u"time"_s, QDateTime::fromMSecsSinceEpoch(q.value(3).toLongLong())}});
    return out;
}

QVariantList Library::topSites(int limit) const
{
    QVariantList out;
    QSet<QString> hosts;
    QSqlQuery q = m_db->run(u"SELECT url, title FROM history ORDER BY visits DESC, last_visit DESC LIMIT 200"_s);
    while (q.next() && out.size() < limit) {
        const QUrl url(q.value(0).toString());
        if (url.host().isEmpty() || hosts.contains(url.host()))
            continue;
        hosts.insert(url.host());
        out.append(QVariantMap{{u"url"_s, url.toString()}, {u"title"_s, q.value(1)}, {u"host"_s, url.host()}});
    }
    return out;
}

void Library::forget(const QString &url)
{
    m_db->run(u"DELETE FROM history WHERE url=?"_s, {url});
    touchHistory();
}

void Library::clearHistory(int hours)
{
    if (hours <= 0)
        m_db->run(u"DELETE FROM history"_s);
    else
        m_db->run(u"DELETE FROM history WHERE last_visit >= ?"_s,
                  {QDateTime::currentDateTime().addSecs(-3600LL * hours).toMSecsSinceEpoch()});
    touchHistory();
}

void Library::expireHistory()
{
    const int days = m_settings->get<int>(u"historyDays"_s);
    if (days > 0)
        m_db->run(u"DELETE FROM history WHERE last_visit < ?"_s,
                  {QDateTime::currentDateTime().addDays(-days).toMSecsSinceEpoch()});
}

QVariantList Library::reading() const
{
    QVariantList out;
    QSqlQuery q = m_db->run(u"SELECT url, title, done FROM reading ORDER BY done, added DESC"_s);
    while (q.next())
        out.append(QVariantMap{{u"url"_s, q.value(0)}, {u"title"_s, q.value(1)}, {u"done"_s, q.value(2).toBool()},
                               {u"host"_s, QUrl(q.value(0).toString()).host()}});
    return out;
}

bool Library::isInReading(const QUrl &url) const
{
    return m_db->scalar(u"SELECT 1 FROM reading WHERE url=?"_s, {key(url)}).isValid();
}

void Library::addReading(const QUrl &url, const QString &title)
{
    if (!isRecordable(url))
        return;
    m_db->run(u"INSERT OR REPLACE INTO reading(url, title, added) VALUES(?,?,?)"_s,
              {key(url), title.isEmpty() ? url.host() : title, QDateTime::currentMSecsSinceEpoch()});
    ++m_readingRevision;
    Q_EMIT readingChanged();
}

void Library::setReadingDone(const QString &url, bool done)
{
    m_db->run(u"UPDATE reading SET done=? WHERE url=?"_s, {done, url});
    ++m_readingRevision;
    Q_EMIT readingChanged();
}

void Library::removeReading(const QString &url)
{
    m_db->run(u"DELETE FROM reading WHERE url=?"_s, {url});
    ++m_readingRevision;
    Q_EMIT readingChanged();
}

bool Library::isBookmarked(const QUrl &url, const QString &workspace) const
{
    return m_db->scalar(u"SELECT 1 FROM bookmarks WHERE url=? AND workspace=?"_s, {url.toString(), workspace}).isValid();
}

void Library::addBookmark(const QUrl &url, const QString &title, const QString &workspace)
{
    if (url.isEmpty())
        return;
    m_db->run(u"INSERT OR IGNORE INTO bookmarks(url, title, workspace, created) VALUES(?,?,?,?)"_s,
              {url.toString(), title.isEmpty() ? url.host() : title, workspace, QDateTime::currentMSecsSinceEpoch()});
    touchBookmarks();
}

void Library::removeBookmark(const QUrl &url, const QString &workspace)
{
    m_db->run(u"DELETE FROM bookmarks WHERE url=? AND workspace=?"_s, {url.toString(), workspace});
    touchBookmarks();
}

void Library::editBookmark(int id, const QString &title, const QString &url)
{
    if (title.trimmed().isEmpty() || QUrl(url).scheme().isEmpty())
        return;
    m_db->run(u"UPDATE OR IGNORE bookmarks SET title=?, url=? WHERE id=?"_s, {title.trimmed(), url, id});
    touchBookmarks();
}

QVariantList Library::bookmarks(const QString &workspace, const QString &search) const
{
    QVariantList out;
    const QString p = like(search);
    QSqlQuery q = m_db->run(u"SELECT id, url, title, workspace FROM bookmarks WHERE (?='' OR workspace=?)"
                            " AND (url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\') ORDER BY created DESC"_s,
                            {workspace.isNull() ? u""_s : workspace, workspace, p, p});
    while (q.next())
        out.append(QVariantMap{{u"id"_s, q.value(0)}, {u"url"_s, q.value(1)}, {u"title"_s, q.value(2)},
                               {u"workspace"_s, q.value(3)}, {u"host"_s, QUrl(q.value(1).toString()).host()}});
    return out;
}

int Library::importBookmarks(const QUrl &file, const QString &workspace)
{
    QFile f(file.toLocalFile());
    if (f.size() > 64 * 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return -1;
    const QString html = QString::fromUtf8(f.readAll());
    static const QRegularExpression link(u"<a\\s[^>]*href=\"([^\"]*)\"[^>]*>(.*?)</a>"_s,
                                         QRegularExpression::CaseInsensitiveOption
                                             | QRegularExpression::DotMatchesEverythingOption);
    int count = 0;
    m_db->begin();
    for (auto it = link.globalMatch(html); it.hasNext();) {
        const auto m = it.next();
        const QUrl url(QTextDocumentFragment::fromHtml(m.captured(1)).toPlainText());
        if (!isRecordable(url))
            continue;
        const QString title = QTextDocumentFragment::fromHtml(m.captured(2)).toPlainText().trimmed();
        count += m_db->run(u"INSERT OR IGNORE INTO bookmarks(url, title, workspace, created) VALUES(?,?,?,?)"_s,
                           {url.toString(), title.isEmpty() ? url.host() : title, workspace,
                            QDateTime::currentMSecsSinceEpoch()}).numRowsAffected();
    }
    m_db->commit();
    touchBookmarks();
    return count;
}

int Library::exportBookmarks(const QUrl &file) const
{
    QSaveFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly))
        return -1;
    const QVariantList all = bookmarks({});
    QString html = u"<!DOCTYPE NETSCAPE-Bookmark-file-1>\n<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html;"
                   " charset=UTF-8\">\n<TITLE>Bookmarks</TITLE>\n<H1>Bookmarks</H1>\n<DL><p>\n"_s;
    for (const QVariant &v : all) {
        const QVariantMap b = v.toMap();
        html += u"  <DT><A HREF=\"%1\">%2</A>\n"_s.arg(b[u"url"_s].toString().toHtmlEscaped(),
                                                      b[u"title"_s].toString().toHtmlEscaped());
    }
    html += u"</DL><p>\n"_s;
    f.write(html.toUtf8());
    return f.commit() ? int(all.size()) : -1;
}

int Library::addBookmarks(const QVariantList &entries, const QString &workspace)
{
    int count = 0;
    m_db->begin();
    for (const QVariant &v : entries) {
        const QVariantMap e = v.toMap();
        const QUrl url(e[u"url"_s].toString());
        if (!isRecordable(url))
            continue;
        const QString title = e[u"title"_s].toString().trimmed();
        count += m_db->run(u"INSERT OR IGNORE INTO bookmarks(url, title, workspace, created) VALUES(?,?,?,?)"_s,
                           {url.toString(), title.isEmpty() ? url.host() : title, workspace,
                            QDateTime::currentMSecsSinceEpoch()}).numRowsAffected();
    }
    m_db->commit();
    touchBookmarks();
    return count;
}

int Library::addHistory(const QVariantList &entries)
{
    const int before = m_db->scalar(u"SELECT count(*) FROM history"_s).toInt();
    m_db->begin();
    for (const QVariant &v : entries) {
        const QVariantMap e = v.toMap();
        const QUrl url(e[u"url"_s].toString());
        if (!isRecordable(url))
            continue;
        m_db->run(u"INSERT INTO history(url, title, visits, last_visit) VALUES(?,?,?,?) ON CONFLICT(url) DO UPDATE SET"
                  " visits=max(visits, excluded.visits), last_visit=max(last_visit, excluded.last_visit)"_s,
                  {url.toString(), e[u"title"_s].toString(), qMax(1, e[u"visits"_s].toInt()), e[u"time"_s].toLongLong()});
    }
    m_db->commit();
    expireHistory();
    touchHistory();
    return m_db->scalar(u"SELECT count(*) FROM history"_s).toInt() - before;
}

QVariantList Library::suggest(const QString &text, const QString &workspace, int limit) const
{
    QVariantList out;
    if (text.trimmed().isEmpty())
        return out;
    QSet<QString> seen;
    const auto add = [&](const QString &kind, const QString &url, const QString &title) {
        if (out.size() >= limit || seen.contains(url))
            return;
        seen.insert(url);
        out.append(QVariantMap{{u"kind"_s, kind}, {u"url"_s, url}, {u"title"_s, title}});
    };
    const QString p = like(text.trimmed());
    QSqlQuery b = m_db->run(u"SELECT url, title FROM bookmarks WHERE url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\'"
                            " ORDER BY workspace=? DESC, created DESC LIMIT 3"_s, {p, p, workspace});
    while (b.next())
        add(u"bookmark"_s, b.value(0).toString(), b.value(1).toString());
    // Often and recently visited first; an address that starts with the text wins.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QSqlQuery h = m_db->run(
        u"SELECT url, title FROM history WHERE url LIKE ? ESCAPE '\\' OR title LIKE ? ESCAPE '\\'"
        " ORDER BY (instr(replace(url,'//www.','//'), '//' || lower(?)) > 0) DESC,"
        " visits * 1.0 / (1 + (? - last_visit) / 86400000.0) DESC LIMIT ?"_s,
        {p, p, text.trimmed(), now, limit});
    while (h.next())
        add(u"history"_s, h.value(0).toString(), h.value(1).toString());
    return out;
}

double Library::zoomFor(const QUrl &url) const
{
    const QVariant v = m_db->scalar(u"SELECT factor FROM zoom WHERE host=?"_s, {url.host()});
    return v.isValid() ? v.toDouble() : m_settings->get<double>(u"defaultZoom"_s);
}

void Library::setZoom(const QUrl &url, double factor)
{
    if (url.host().isEmpty())
        return;
    if (qFuzzyCompare(factor, m_settings->get<double>(u"defaultZoom"_s)))
        m_db->run(u"DELETE FROM zoom WHERE host=?"_s, {url.host()});
    else
        m_db->run(u"INSERT OR REPLACE INTO zoom VALUES(?,?)"_s, {url.host(), factor});
}
