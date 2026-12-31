// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Importer.h"

#include "../platform/Vault.h"
#include "Library.h"
#include "Profiles.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJSEngine>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUrl>
#include <QtConcurrentRun>
#ifdef AETHER_HAS_OPENSSL
#include <openssl/evp.h>
#endif

#include <functional>

using namespace Qt::StringLiterals;

namespace {
void collect(const QJsonObject &node, QVariantList &out)
{
    if (node[u"type"_s] == u"url"_s)
        out.append(QVariantMap{{u"url"_s, node[u"url"_s].toString()}, {u"title"_s, node[u"name"_s].toString()}});
    for (const QJsonValue &c : node[u"children"_s].toArray())
        collect(c.toObject(), out);
}

// Runs a query on a private copy of a database, row by row.
bool rows(const QString &file, const QString &sql, const std::function<void(const QSqlQuery &)> &take)
{
    QTemporaryDir dir;
    const QString copy = dir.filePath(u"copy"_s);
    if (!QFile::copy(file, copy))
        return false;
    for (const QString &tail : {u"-wal"_s, u"-journal"_s})
        if (QFile::exists(file + tail))
            QFile::copy(file + tail, copy + tail);
    bool ok = false;
    const QString name = u"import-"_s + dir.path();
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, name);
        db.setDatabaseName(copy);
        if (db.open()) {
            QSqlQuery q(db);
            ok = q.exec(sql);
            while (ok && q.next())
                take(q);
        }
    }
    QSqlDatabase::removeDatabase(name);
    return ok;
}

// Columns: url, title, visits, time.
bool read(const QString &file, const QString &sql, QVariantList &out)
{
    return rows(file, sql, [&](const QSqlQuery &q) {
        out.append(QVariantMap{{u"url"_s, q.value(0)}, {u"title"_s, q.value(1)}, {u"visits"_s, q.value(2)}, {u"time"_s, q.value(3)}});
    });
}

QString originOf(const QString &address)
{
    const QUrl u(address.trimmed().contains(u"://") ? address.trimmed() : u"https://"_s + address.trimmed());
    if (u.host().isEmpty() || !u.scheme().startsWith(u"http"))
        return {};
    return u.scheme() + u"://"_s + u.host() + (u.port() > 0 ? u':' + QString::number(u.port()) : QString());
}

QString cookieFile(const QString &profile)
{
    for (const QString &name : {u"/Network/Cookies"_s, u"/Cookies"_s})
        if (QFile::exists(profile + name))
            return profile + name;
    return {};
}
}

Importer::Importer(Library *library, const QString &home, QObject *parent)
    : QObject(parent), m_library(library), m_home(home)
{
}

QList<Importer::Source> Importer::find() const
{
    static constexpr struct { const char *name, *dir, *secret; } chromium[] = {
        {"Brave", ".config/BraveSoftware/Brave-Browser", "brave"}, {"Chrome", ".config/google-chrome", "chrome"},
        {"Chromium", ".config/chromium", "chromium"}, {"Edge", ".config/microsoft-edge", "msedge"},
        {"Vivaldi", ".config/vivaldi", "vivaldi"}, {"Opera", ".config/opera", "opera"}, {"Opera GX", ".config/opera-gx", "opera"},
        {"Thorium", ".config/thorium", "thorium"}, {"Helium", ".config/net.imput.helium", "helium"},
        {"Brave (Flatpak)", ".var/app/com.brave.Browser/config/BraveSoftware/Brave-Browser", "brave"},
        {"Chrome (Flatpak)", ".var/app/com.google.Chrome/config/google-chrome", "chrome"},
        {"Chromium (Flatpak)", ".var/app/org.chromium.Chromium/config/chromium", "chromium"}};
    QList<Source> out;
    for (const auto &b : chromium) {
        const QDir root(m_home + u'/' + QLatin1StringView(b.dir));
        const QString secret = QString::fromLatin1(b.secret);
        const auto holds = [](const QString &dir) { return QFile::exists(dir + u"/History") || QFile::exists(dir + u"/Bookmarks"); };
        if (holds(root.path())) // Opera has no folder per profile
            out.append({root.path(), QString::fromLatin1(b.name), false, secret});
        for (const QString &profile : root.entryList({u"Default"_s, u"Profile *"_s}, QDir::Dirs))
            if (holds(root.filePath(profile)))
                out.append({root.filePath(profile), profile == u"Default" ? QString::fromLatin1(b.name) : QLatin1StringView(b.name) + u", "_s + profile, false, secret});
    }
    static constexpr struct { const char *name, *dir; } mozilla[] = {
        {"Firefox", ".mozilla/firefox"}, {"Firefox", ".config/mozilla/firefox"}, {"Zen", ".zen"}, {"Zen", ".config/zen"}, {"LibreWolf", ".librewolf"},
        {"Waterfox", ".waterfox"}, {"Floorp", ".floorp"}, {"Firefox (Flatpak)", ".var/app/org.mozilla.firefox/.mozilla/firefox"},
        {"Zen (Flatpak)", ".var/app/app.zen_browser.zen/.zen"}, {"Firefox (Snap)", "snap/firefox/common/.mozilla/firefox"}};
    for (const auto &b : mozilla) {
        const QDir root(m_home + u'/' + QLatin1StringView(b.dir));
        for (const QString &profile : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (QFile::exists(root.filePath(profile + u"/places.sqlite")))
                out.append({root.filePath(profile), QLatin1StringView(b.name) + u", "_s + profile.section(u'.', 1), true, {}});
    }
    return out;
}

QVariantList Importer::sources() const
{
    QVariantList out;
    for (const Source &s : find())
        out.append(QVariantMap{{u"id"_s, s.id}, {u"name"_s, s.name}, {u"firefox"_s, s.firefox},
                               {u"passwords"_s, !s.firefox && QFile::exists(s.id + u"/Login Data")},
                               {u"cookies"_s, s.firefox ? QFile::exists(s.id + u"/cookies.sqlite") : !cookieFile(s.id).isEmpty()}});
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
                                           " WHERE visit_count > 0 AND hidden = 0 ORDER BY last_visit_date DESC LIMIT 100000"_s, found)
            : !QFile::exists(id + u"/History")
                || read(id + u"/History", u"SELECT url, title, visit_count, last_visit_time / 1000 - 11644473600000 FROM urls"
                                          " WHERE hidden = 0 ORDER BY last_visit_time DESC LIMIT 100000"_s, found);
        if (!ok)
            return {{u"error"_s, tr("Its history could not be read.")}};
        out[u"history"_s] = m_library->addHistory(found);
    }
    return out;
}

// ---- passwords and cookies --------------------------------------------------

QByteArray Importer::unlock(const QByteArray &sealed, const QByteArray &password, bool *ok)
{
    *ok = false;
    if (!sealed.startsWith("v10") && !sealed.startsWith("v11")) {
        *ok = !sealed.isEmpty(); // kept as it is
        return sealed;
    }
#ifdef AETHER_HAS_OPENSSL
    // "v10" means that the browser found no secret store and used a well-known word.
    const QByteArray word = sealed.startsWith("v10") ? QByteArray("peanuts") : password;
    unsigned char key[16];
    const QByteArray iv(16, ' ');
    if (PKCS5_PBKDF2_HMAC_SHA1(word.constData(), int(word.size()), reinterpret_cast<const unsigned char *>("saltysalt"), 9, 1, 16, key) != 1)
        return {};
    QByteArray out(sealed.size() + 16, 0);
    int n = 0, rest = 0;
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    const bool done = EVP_DecryptInit_ex(c, EVP_aes_128_cbc(), nullptr, key, reinterpret_cast<const unsigned char *>(iv.constData())) == 1
        && EVP_DecryptUpdate(c, reinterpret_cast<unsigned char *>(out.data()), &n, reinterpret_cast<const unsigned char *>(sealed.constData()) + 3, int(sealed.size()) - 3) == 1
        && EVP_DecryptFinal_ex(c, reinterpret_cast<unsigned char *>(out.data()) + n, &rest) == 1;
    EVP_CIPHER_CTX_free(c);
    if (!done)
        return {};
    out.truncate(n + rest);
    *ok = true;
    return out;
#else
    Q_UNUSED(password)
    return {};
#endif
}

// Runs on a worker thread.
Importer::Haul Importer::secretsOf(const Source &source, bool passwords, bool cookies, QByteArray key)
{
    Haul out;
    if (source.firefox) {
        if (cookies && !rows(source.id + u"/cookies.sqlite", u"SELECT name, value, host, path, expiry, isSecure, isHttpOnly, sameSite FROM moz_cookies WHERE originAttributes = ''"_s, [&](const QSqlQuery &q) {
                QNetworkCookie c(q.value(0).toByteArray(), q.value(1).toByteArray());
                c.setDomain(q.value(2).toString());
                c.setPath(q.value(3).toString());
                const qint64 until = q.value(4).toLongLong(); // seconds, in newer versions milliseconds
                c.setExpirationDate(until > 100'000'000'000 ? QDateTime::fromMSecsSinceEpoch(until) : QDateTime::fromSecsSinceEpoch(until));
                c.setSecure(q.value(5).toBool());
                c.setHttpOnly(q.value(6).toBool());
                const int same = q.value(7).toInt();
                c.setSameSitePolicy(same == 1 ? QNetworkCookie::SameSite::Lax : same == 2 ? QNetworkCookie::SameSite::Strict : same == 0 && c.isSecure() ? QNetworkCookie::SameSite::None : QNetworkCookie::SameSite::Default);
                out.cookies.append(c);
            }))
            out.error = tr("Its cookies could not be read.");
        return out;
    }
    if (key.isEmpty())
        key = Vault::secretOfBrowser(source.secret);
    if (passwords && !rows(source.id + u"/Login Data", u"SELECT origin_url, username_value, password_value FROM logins WHERE blacklisted_by_user = 0"_s, [&](const QSqlQuery &q) {
            const QString origin = originOf(q.value(0).toString());
            const QByteArray sealed = q.value(2).toByteArray();
            if (origin.isEmpty() || sealed.isEmpty())
                return;
            bool ok = false;
            const QByteArray text = unlock(sealed, key, &ok);
            if (ok && !text.isEmpty())
                out.logins.append({origin, q.value(1).toString(), QString::fromUtf8(text)});
            else
                ++out.unreadable;
        }))
        out.error = tr("Its passwords could not be read.");
    if (cookies && !rows(cookieFile(source.id), u"SELECT host_key, name, value, encrypted_value, path, expires_utc, is_secure, is_httponly, samesite FROM cookies"_s, [&](const QSqlQuery &q) {
            const QString host = q.value(0).toString();
            QByteArray value = q.value(2).toByteArray();
            if (const QByteArray sealed = q.value(3).toByteArray(); !sealed.isEmpty()) {
                bool ok = false;
                value = unlock(sealed, key, &ok);
                if (!ok) {
                    ++out.unreadable;
                    return;
                }
                // Newer versions put a hash of the site in front.
                if (const QByteArray mark = QCryptographicHash::hash(host.toUtf8(), QCryptographicHash::Sha256); value.startsWith(mark))
                    value.remove(0, mark.size());
            }
            QNetworkCookie c(q.value(1).toByteArray(), value);
            c.setDomain(host);
            c.setPath(q.value(4).toString());
            if (const qint64 until = q.value(5).toLongLong(); until > 0)
                c.setExpirationDate(QDateTime::fromMSecsSinceEpoch(until / 1000 - 11644473600000));
            c.setSecure(q.value(6).toBool());
            c.setHttpOnly(q.value(7).toBool());
            const int same = q.value(8).toInt();
            c.setSameSitePolicy(same == 0 ? QNetworkCookie::SameSite::None : same == 1 ? QNetworkCookie::SameSite::Lax : same == 2 ? QNetworkCookie::SameSite::Strict : QNetworkCookie::SameSite::Default);
            out.cookies.append(c);
        }))
        out.error = tr("Its cookies could not be read.");
    return out;
}

void Importer::finish(const QJSValue &done, const QVariantMap &answer)
{
    if (QJSEngine *engine = qjsEngine(this); engine && done.isCallable())
        done.call({engine->toScriptValue(answer)});
}

void Importer::take(const QString &id, const QVariantMap &what, const QString &workspace, const QString &profile, const QJSValue &done)
{
    QVariantMap answer = run(id, workspace, what[u"bookmarks"_s].toBool(), what[u"history"_s].toBool());
    const QList<Source> known = find();
    const auto s = std::find_if(known.begin(), known.end(), [&](const Source &k) { return k.id == id; });
    const bool passwords = what[u"passwords"_s].toBool() && s != known.end() && !s->firefox, cookies = what[u"cookies"_s].toBool() && s != known.end();
    if (s == known.end() || (!passwords && !cookies)) {
        QMetaObject::invokeMethod(this, [this, done, answer] { finish(done, answer); }, Qt::QueuedConnection);
        return;
    }
    QtConcurrent::run(&Importer::secretsOf, *s, passwords, cookies, m_testSecret).then(this, [this, done, answer, profile](const Haul &haul) mutable {
        if (!haul.error.isEmpty())
            answer[u"error"_s] = haul.error;
        if (haul.unreadable)
            answer[u"unreadable"_s] = haul.unreadable;
        if (m_profiles && !haul.cookies.isEmpty())
            answer[u"cookies"_s] = m_profiles->addCookies(profile, haul.cookies);
        if (!m_vault || haul.logins.isEmpty()) {
            finish(done, answer);
            return;
        }
        m_vault->addMissing(haul.logins, [this, done, answer, all = int(haul.logins.size())](int added, int kept) mutable {
            if (all > added + kept)
                answer[u"failed"_s] = all - added - kept;
            answer[u"passwords"_s] = added;
            answer[u"kept"_s] = kept;
            finish(done, answer);
        });
    });
}

QList<Importer::Login> Importer::loginsInCsv(const QString &text, bool *understood)
{
    QList<QStringList> table;
    QStringList row;
    QString cell;
    bool quoted = false;
    const auto endCell = [&] { row.append(cell); cell.clear(); };
    for (qsizetype i = text.startsWith(QChar(0xfeff)) ? 1 : 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (quoted) {
            if (c != u'"')
                cell += c;
            else if (i + 1 < text.size() && text[i + 1] == u'"')
                cell += text[++i];
            else
                quoted = false;
        } else if (c == u'"') {
            quoted = true;
        } else if (c == u',') {
            endCell();
        } else if (c == u'\n' || c == u'\r') {
            if (!row.isEmpty() || !cell.isEmpty()) {
                endCell();
                table.append(std::exchange(row, {}));
            }
        } else {
            cell += c;
        }
    }
    if (!row.isEmpty() || !cell.isEmpty()) {
        endCell();
        table.append(row);
    }
    const auto column = [&](const QStringList &names) {
        for (qsizetype i = 0; !table.isEmpty() && i < table[0].size(); ++i)
            if (names.contains(table[0][i].trimmed().toLower()))
                return i;
        return qsizetype(-1);
    };
    const qsizetype url = column({u"url"_s, u"login_uri"_s, u"website"_s, u"origin"_s, u"web site"_s, u"urls"_s}),
                    user = column({u"username"_s, u"login_username"_s, u"user"_s, u"login"_s, u"email"_s, u"login name"_s}),
                    password = column({u"password"_s, u"login_password"_s});
    if (understood)
        *understood = url >= 0 && password >= 0;
    QList<Login> out;
    if (url < 0 || password < 0)
        return out;
    for (const QStringList &r : std::as_const(table).mid(1)) {
        const QString origin = originOf(r.value(url));
        if (!origin.isEmpty() && !r.value(password).isEmpty())
            out.append({origin, r.value(user), r.value(password)});
    }
    return out;
}

void Importer::passwordsFromFile(const QUrl &file, const QJSValue &done)
{
    QFile f(file.toLocalFile());
    bool understood = false;
    QList<Login> logins;
    if (f.size() < 32 * 1024 * 1024 && f.open(QIODevice::ReadOnly))
        logins = loginsInCsv(QString::fromUtf8(f.readAll()), &understood);
    if (!understood || !m_vault) {
        finish(done, {{u"error"_s, tr("This file has no columns for addresses and passwords.")}});
        return;
    }
    m_vault->addMissing(logins, [this, done, all = int(logins.size())](int added, int kept) { finish(done, {{u"passwords"_s, added}, {u"kept"_s, kept}, {u"failed"_s, all - added - kept}}); });
}
