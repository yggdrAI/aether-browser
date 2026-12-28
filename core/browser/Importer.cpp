// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Importer.h"

#include "Library.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>

using namespace Qt::StringLiterals;

namespace {
void collect(const QJsonObject &node, QVariantList &out)
{
    if (node[u"type"_s] == u"url"_s)
        out.append(QVariantMap{{u"url"_s, node[u"url"_s].toString()}, {u"title"_s, node[u"name"_s].toString()}});
    for (const QJsonValue &c : node[u"children"_s].toArray())
        collect(c.toObject(), out);
}

// Runs a query on a private copy of a database. Columns: url, title, visits, time.
bool read(const QString &file, const QString &sql, QVariantList &out)
{
    QTemporaryDir dir;
    const QString copy = dir.filePath(u"copy"_s);
    if (!QFile::copy(file, copy))
        return false;
    for (const QString &tail : {u"-wal"_s, u"-journal"_s})
        if (QFile::exists(file + tail))
            QFile::copy(file + tail, copy + tail);
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, u"import"_s);
        db.setDatabaseName(copy);
        if (db.open()) {
            QSqlQuery q(db);
            ok = q.exec(sql);
            while (ok && q.next())
                out.append(QVariantMap{{u"url"_s, q.value(0)}, {u"title"_s, q.value(1)}, {u"visits"_s, q.value(2)},
                                       {u"time"_s, q.value(3)}});
        }
    }
    QSqlDatabase::removeDatabase(u"import"_s);
    return ok;
}
}

Importer::Importer(Library *library, const QString &home, QObject *parent)
    : QObject(parent), m_library(library), m_home(home)
{
}

QList<Importer::Source> Importer::find() const
{
    static constexpr struct { const char *name, *dir; } chromium[] = {
        {"Brave", ".config/BraveSoftware/Brave-Browser"}, {"Chrome", ".config/google-chrome"},
        {"Chromium", ".config/chromium"}, {"Edge", ".config/microsoft-edge"}, {"Vivaldi", ".config/vivaldi"}};
    QList<Source> out;
    for (const auto &b : chromium) {
        const QDir root(m_home + u'/' + QLatin1StringView(b.dir));
        for (const QString &profile : root.entryList({u"Default"_s, u"Profile *"_s}, QDir::Dirs))
            if (QFile::exists(root.filePath(profile + u"/History")) || QFile::exists(root.filePath(profile + u"/Bookmarks")))
                out.append({root.filePath(profile), profile == u"Default" ? QString::fromLatin1(b.name) : QLatin1StringView(b.name) + u", "_s + profile, false});
    }
    for (const QString &dir : {u".mozilla/firefox"_s, u".config/mozilla/firefox"_s}) {
        const QDir root(m_home + u'/' + dir);
        for (const QString &profile : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (QFile::exists(root.filePath(profile + u"/places.sqlite")))
                out.append({root.filePath(profile), u"Firefox, "_s + profile.section(u'.', 1), true});
    }
    return out;
}

QVariantList Importer::sources() const
{
    QVariantList out;
    for (const Source &s : find())
        out.append(QVariantMap{{u"id"_s, s.id}, {u"name"_s, s.name}});
    return out;
}

QVariantMap Importer::run(const QString &id, const QString &workspace, bool bookmarks, bool history)
{
    const QList<Source> known = find(); // only places found by itself, never any path
    const auto s = std::find_if(known.begin(), known.end(), [&](const Source &k) { return k.id == id; });
    if (s == known.end())
        return {{u"error"_s, tr("This browser is no longer there.")}};
    QVariantMap out;
    if (bookmarks) {
        QVariantList found;
        bool ok = true;
        if (s->firefox) {
            ok = read(id + u"/places.sqlite", u"SELECT p.url, coalesce(b.title, p.title, ''), 1, 0 FROM moz_bookmarks b"
                                              " JOIN moz_places p ON p.id = b.fk WHERE b.type = 1"_s, found);
        } else if (QFile f(id + u"/Bookmarks"); f.open(QIODevice::ReadOnly)) {
            const QJsonObject roots = QJsonDocument::fromJson(f.readAll()).object()[u"roots"_s].toObject();
            for (const QJsonValue &r : roots)
                collect(r.toObject(), found);
        }
        if (!ok)
            return {{u"error"_s, tr("Its bookmarks could not be read.")}};
        out[u"bookmarks"_s] = m_library->addBookmarks(found, workspace);
    }
    if (history) {
        QVariantList found;
        // Chromium counts microseconds since 1601, Firefox since 1970.
        const bool ok = s->firefox
            ? read(id + u"/places.sqlite", u"SELECT url, coalesce(title, ''), visit_count, last_visit_date / 1000 FROM moz_places"
                                           " WHERE visit_count > 0 AND hidden = 0 ORDER BY last_visit_date DESC LIMIT 20000"_s, found)
            : !QFile::exists(id + u"/History")
                || read(id + u"/History", u"SELECT url, title, visit_count, last_visit_time / 1000 - 11644473600000 FROM urls"
                                          " WHERE hidden = 0 ORDER BY last_visit_time DESC LIMIT 20000"_s, found);
        if (!ok)
            return {{u"error"_s, tr("Its history could not be read.")}};
        out[u"history"_s] = m_library->addHistory(found);
    }
    return out;
}
