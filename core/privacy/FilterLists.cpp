// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "FilterLists.h"

#include "../storage/Database.h"
#include "../storage/Settings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFutureWatcher>
#include <QNetworkReply>
#include <QSaveFile>
#include <QUuid>
#include <QtConcurrentRun>

using namespace Qt::StringLiterals;

namespace {
constexpr qint64 kMaxListBytes = 24 * 1024 * 1024;
const QStringList kCategories = {u"custom"_s, u"malware"_s, u"ads"_s, u"trackers"_s, u"social"_s};

// Which scriptlets the rules of a list may call.
enum Trust { Plain, Builtin, Trusted };
struct Source { QString file; Trust trust; };

QByteArray readFile(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

// Runs on a worker thread. A cached engine is used if its inputs are the same.
std::shared_ptr<FilterEngine> build(const QList<Source> &files, const QByteArray &own, const QString &cachePath)
{
    QByteArray text[3] = {{}, {}, own + '\n'};
    for (const Source &f : files)
        text[f.trust] += readFile(f.file) + '\n';
    if ((text[0] + text[1] + text[2]).trimmed().isEmpty())
        return nullptr;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const QByteArray &t : text)
        hash.addData(QCryptographicHash::hash(t, QCryptographicHash::Sha256));
    const QByteArray key = "aether2:" + hash.result().toHex() + '\n';
    const QByteArray cached = readFile(cachePath);
    if (cached.startsWith(key))
        if (auto engine = FilterEngine::load(cached.sliced(key.size())))
            return engine;
    auto engine = FilterEngine::compile(text[Plain], text[Builtin], text[Trusted]);
    if (engine)
        writeFile(cachePath, key + engine->serialize());
    return engine;
}
}

FilterLists::FilterLists(Database *db, Settings *settings, const QString &dataDir, const QString &cacheDir,
                         QObject *parent)
    : QAbstractListModel(parent), m_db(db), m_settings(settings), m_dir(dataDir + u"/filters"), m_cacheDir(cacheDir)
{
    QDir().mkpath(m_dir);
    QDir().mkpath(m_cacheDir);

    struct Builtin { const char *id, *title, *url, *category; bool enabled; };
    static constexpr Builtin builtins[] = {
        {"easylist", "EasyList", "https://easylist.to/easylist/easylist.txt", "ads", true},
        {"easyprivacy", "EasyPrivacy", "https://easylist.to/easylist/easyprivacy.txt", "trackers", true},
        {"fanboy-social", "Fanboy's Social Blocking List", "https://easylist.to/easylist/fanboy-social.txt", "social", true},
        // uBlock Origin's own lists carry what the busiest sites need, such as YouTube.
        {"ublock-filters", "uBlock filters", "https://ublockorigin.github.io/uAssets/filters/filters.min.txt", "ads", true},
        {"ublock-quick-fixes", "uBlock quick fixes", "https://ublockorigin.github.io/uAssets/filters/quick-fixes.min.txt", "ads", true},
        {"ublock-unbreak", "uBlock unbreak", "https://ublockorigin.github.io/uAssets/filters/unbreak.min.txt", "ads", true},
        {"ublock-privacy", "uBlock privacy", "https://ublockorigin.github.io/uAssets/filters/privacy.min.txt", "trackers", true},
        {"adguard-url-tracking", "AdGuard URL tracking protection", "https://filters.adtidy.org/extension/ublock/filters/17.txt", "trackers", true},
        {"ublock-badware", "uBlock badware risks", "https://ublockorigin.github.io/uAssets/filters/badware.min.txt", "malware", true},
        {"peter-lowe", "Peter Lowe's ad and tracking servers", "https://pgl.yoyo.org/adservers/serverlist.php?hostformat=adblockplus&showintro=0&mimetype=plaintext", "ads", true},
        {"phishing", "Phishing sites", "https://malware-filter.gitlab.io/malware-filter/phishing-filter-ag.txt", "malware", true},
        {"cookie-banners", "Cookie banners", "https://secure.fanboy.co.nz/fanboy-cookiemonster_ubo.txt", "social", false},
        {"ublock-annoyances", "uBlock annoyances", "https://ublockorigin.github.io/uAssets/filters/annoyances.min.txt", "social", false},
    };
    for (const Builtin &b : builtins)
        db->run(u"INSERT INTO filter_lists(id, title, url, category, enabled, builtin) VALUES(?,?,?,?,?,1)"
                " ON CONFLICT(id) DO UPDATE SET url=excluded.url"_s,
                {QString::fromLatin1(b.id), QString::fromLatin1(b.title), QString::fromLatin1(b.url),
                 QString::fromLatin1(b.category), b.enabled});

    QSqlQuery q = db->run(u"SELECT id, title, url, category, enabled, builtin, updated, rules, error FROM filter_lists"
                          " ORDER BY builtin DESC, rowid"_s);
    while (q.next()) {
        List l;
        l.id = q.value(0).toString();
        l.title = q.value(1).toString();
        l.url = q.value(2).toString();
        l.category = q.value(3).toString();
        l.enabled = q.value(4).toBool();
        l.builtin = q.value(5).toBool();
        if (const qint64 t = q.value(6).toLongLong())
            l.updated = QDateTime::fromMSecsSinceEpoch(t);
        l.rules = q.value(7).toInt();
        l.error = q.value(8).toString();
        m_lists.append(l);
    }
    m_customRules = QString::fromUtf8(readFile(m_dir + u"/custom-rules.txt"));

    m_network.setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    m_compileTimer.setSingleShot(true);
    m_compileTimer.setInterval(150);
    connect(&m_compileTimer, &QTimer::timeout, this, &FilterLists::recompile);
    m_updateTimer.setInterval(30 * 60 * 1000);
    connect(&m_updateTimer, &QTimer::timeout, this, &FilterLists::updateDue);
}

FilterLists::~FilterLists() = default;

void FilterLists::start()
{
    recompile();
    m_updateTimer.start();
    QTimer::singleShot(1500, this, &FilterLists::updateDue);
}

QHash<int, QByteArray> FilterLists::roleNames() const
{
    return {{IdRole, "listId"}, {TitleRole, "title"}, {UrlRole, "url"}, {CategoryRole, "category"},
            {EnabledRole, "listEnabled"}, {BuiltinRole, "builtin"}, {UpdatedRole, "updated"},
            {RulesRole, "rules"}, {ErrorRole, "error"}, {UpdatingRole, "updating"}};
}

QVariant FilterLists::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_lists.size())
        return {};
    const List &l = m_lists[index.row()];
    switch (role) {
    case IdRole: return l.id;
    case TitleRole: return l.title;
    case UrlRole: return l.url;
    case CategoryRole: return l.category;
    case EnabledRole: return l.enabled;
    case BuiltinRole: return l.builtin;
    case UpdatedRole: return l.updated;
    case RulesRole: return l.rules;
    case ErrorRole: return l.error;
    case UpdatingRole: return l.updating;
    }
    return {};
}

int FilterLists::ruleCount() const
{
    int n = 0;
    for (const List &l : m_lists)
        if (l.enabled)
            n += l.rules;
    return n;
}

QDateTime FilterLists::lastUpdate() const
{
    QDateTime newest;
    for (const List &l : m_lists)
        if (l.enabled && l.updated.isValid() && (!newest.isValid() || l.updated > newest))
            newest = l.updated;
    return newest;
}

int FilterLists::rowOf(const QString &id) const
{
    for (int i = 0; i < m_lists.size(); ++i)
        if (m_lists[i].id == id)
            return i;
    return -1;
}

QString FilterLists::filePath(const QString &id) const { return m_dir + u'/' + id + u".txt"; }

void FilterLists::touch(int row)
{
    Q_EMIT dataChanged(index(row), index(row));
    ++m_revision;
    Q_EMIT statusChanged();
}

void FilterLists::store(int row)
{
    const List &l = m_lists[row];
    m_db->run(u"UPDATE filter_lists SET title=?, enabled=?, updated=?, rules=?, error=? WHERE id=?"_s,
              {l.title, l.enabled, l.updated.isValid() ? l.updated.toMSecsSinceEpoch() : 0, l.rules,
               l.error.isNull() ? u""_s : l.error, l.id});
}

QString FilterLists::refuse(const QByteArray &body, int previousRules, int *rules)
{
    if (body.size() > kMaxListBytes)
        return tr("the file is too large");
    const QByteArray start = body.left(512).trimmed().toLower();
    if (start.startsWith("<!doctype") || start.startsWith("<html") || start.startsWith("<?xml"))
        return tr("the server sent a web page instead of a filter list");
    if (body.contains('\0'))
        return tr("the file is not text");
    const QJsonObject s = FilterEngine::summary(body);
    const int valid = s[u"network"_s].toInt() + s[u"cosmetic"_s].toInt();
    if (rules)
        *rules = valid;
    if (valid == 0)
        return tr("no usable rules were found");
    if (s[u"invalid"_s].toInt() > valid)
        return tr("most lines are not valid filter rules");
    if (previousRules > 1000 && valid < previousRules / 2)
        return tr("the list lost more than half of its rules, so the previous copy was kept");
    return {};
}

void FilterLists::updateAll()
{
    for (int i = 0; i < m_lists.size(); ++i)
        if (m_lists[i].enabled)
            download(i);
}

void FilterLists::updateDue()
{
    if (!m_settings->flag(u"autoUpdateLists"_s))
        return;
    const QDateTime due = QDateTime::currentDateTime().addSecs(-3600LL * qMax(6, m_settings->get<int>(u"updateHours"_s)));
    for (int i = 0; i < m_lists.size(); ++i) {
        const List &l = m_lists[i];
        if (l.enabled && (!l.updated.isValid() || l.updated < due || !QFile::exists(filePath(l.id))))
            download(i);
    }
}

void FilterLists::download(int row)
{
    List &l = m_lists[row];
    if (l.updating)
        return;
    const QUrl url(l.url);
    if (url.scheme() != u"https")
        return;
    l.updating = true;
    ++m_downloads;
    touch(row);
    QNetworkRequest request(url);
    request.setTransferTimeout(30000);
    // A generic name: the list host does not need to know more.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Mozilla/5.0"_s);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64) {
        if (got > kMaxListBytes)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, id = l.id, reply] { finished(id, reply); });
}

void FilterLists::finished(const QString &id, QNetworkReply *reply)
{
    reply->deleteLater();
    --m_downloads;
    const int row = rowOf(id);
    if (row < 0) {
        ++m_revision;
        Q_EMIT statusChanged();
        return;
    }
    List &l = m_lists[row];
    l.updating = false;
    const QByteArray body = reply->readAll();
    int rules = 0;
    QString problem = reply->error() == QNetworkReply::NoError ? refuse(body, l.rules, &rules) : reply->errorString();
    if (problem.isEmpty() && !writeFile(filePath(id), body))
        problem = tr("the file could not be saved");
    l.error = problem;
    if (problem.isEmpty()) {
        l.updated = QDateTime::currentDateTime();
        l.rules = rules;
        if (!l.builtin)
            if (const QString t = FilterEngine::summary(body)[u"title"_s].toString().left(80); !t.isEmpty())
                l.title = t;
        m_compileTimer.start();
    } else {
        Q_EMIT updateFailed(l.title, problem);
    }
    store(row);
    touch(row);
}

bool FilterLists::isEnabled(const QString &id) const
{
    const auto l = std::find_if(m_lists.begin(), m_lists.end(), [&](const List &e) { return e.id == id; });
    return l != m_lists.end() && l->enabled;
}

void FilterLists::setEnabled(const QString &id, bool enabled)
{
    const int row = rowOf(id);
    if (row < 0 || m_lists[row].enabled == enabled)
        return;
    m_lists[row].enabled = enabled;
    store(row);
    touch(row);
    if (enabled && !QFile::exists(filePath(id)))
        download(row);
    m_compileTimer.start();
}

QString FilterLists::addList(const QString &address, const QString &category)
{
    const QUrl url(address.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.scheme() != u"https" || url.host().isEmpty())
        return tr("Enter an https:// address. Lists are not accepted over unencrypted connections.");
    if (!kCategories.contains(category) || category == u"custom" || category == u"malware")
        return tr("Choose a category.");
    for (const List &l : m_lists)
        if (QUrl(l.url) == url)
            return tr("This list is already there.");
    List l;
    l.id = u"list-"_s + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    l.title = url.host();
    l.url = url.toString();
    l.category = category;
    l.enabled = true;
    const int row = int(m_lists.size());
    beginInsertRows({}, row, row);
    m_lists.append(l);
    endInsertRows();
    m_db->run(u"INSERT INTO filter_lists(id, title, url, category, enabled, builtin) VALUES(?,?,?,?,1,0)"_s,
              {l.id, l.title, l.url, l.category});
    download(row);
    return {};
}

void FilterLists::removeList(const QString &id)
{
    const int row = rowOf(id);
    if (row < 0 || m_lists[row].builtin)
        return;
    beginRemoveRows({}, row, row);
    m_lists.removeAt(row);
    endRemoveRows();
    m_db->run(u"DELETE FROM filter_lists WHERE id=?"_s, {id});
    QFile::remove(filePath(id));
    m_compileTimer.start();
    ++m_revision;
    Q_EMIT statusChanged();
}

QVariantList FilterLists::checkRules(const QString &text) const
{
    QVariantList bad;
    int n = 0;
    for (const QString &line : text.split(u'\n')) {
        ++n;
        if (FilterEngine::ruleKind(line) == FilterEngine::InvalidRule)
            bad.append(QVariantMap{{u"line"_s, n}, {u"text"_s, line.trimmed().left(80)}});
    }
    return bad;
}

QString FilterLists::saveCustomRules(const QString &text)
{
    if (!writeFile(m_dir + u"/custom-rules.txt", text.toUtf8()))
        return tr("The rules could not be saved.");
    if (text != m_customRules) {
        m_customRules = text;
        Q_EMIT customRulesChanged();
        m_compileTimer.start();
    }
    return {};
}

void FilterLists::addCustomRule(const QString &rule)
{
    if (FilterEngine::ruleKind(rule) == FilterEngine::InvalidRule || m_customRules.split(u'\n').contains(rule))
        return;
    QString text = m_customRules;
    if (!text.isEmpty() && !text.endsWith(u'\n'))
        text += u'\n';
    saveCustomRules(text + rule + u'\n');
}

void FilterLists::removeCustomRule(const QString &rule)
{
    QStringList lines = m_customRules.split(u'\n');
    if (lines.removeAll(rule))
        saveCustomRules(lines.join(u'\n'));
}

void FilterLists::recompile()
{
    if (m_compiling) {
        m_compileAgain = true;
        return;
    }
    m_compiling = true;
    ++m_revision;
    Q_EMIT statusChanged();

    using Engines = QHash<QString, std::shared_ptr<FilterEngine>>;
    QHash<QString, QList<Source>> files;
    for (const List &l : m_lists)
        if (l.enabled && QFile::exists(filePath(l.id)))
            files[l.category].append({filePath(l.id), l.id.startsWith(u"ublock-") ? Trusted : l.builtin ? Builtin : Plain});

    auto *watcher = new QFutureWatcher<Engines>(this);
    connect(watcher, &QFutureWatcher<Engines>::finished, this, [this, watcher] {
        m_engines = watcher->result();
        watcher->deleteLater();
        m_compiling = false;
        Q_EMIT enginesChanged();
        ++m_revision;
        Q_EMIT statusChanged();
        if (std::exchange(m_compileAgain, false))
            recompile();
    });
    watcher->setFuture(QtConcurrent::run([files, custom = m_customRules.toUtf8(), cache = m_cacheDir] {
        Engines out;
        for (const QString &c : kCategories)
            if (auto e = build(files.value(c), c == u"custom" ? custom : QByteArray(), cache + u"/engine-" + c + u".bin"))
                out.insert(c, e);
        return out;
    }));
}
