// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Downloads.h"

#include "../storage/Database.h"
#include "../storage/Settings.h"

#ifdef AETHER_HAS_DBUS
#include <QDBusConnection>
#include <QDBusMessage>
#else
#include <QProcess>
#endif
#include "platform/Graphics.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QWebEngineDownloadRequest>

using namespace Qt::StringLiterals;
using Request = QWebEngineDownloadRequest;

namespace {
const QString kSuffix = u".unconfirmed"_s;
}

QString Downloads::Item::diskPath() const { return state == u"done" || warning.isEmpty() ? path : path + kSuffix; }

Downloads::Downloads(Database *db, Settings *settings, QObject *parent)
    : QAbstractListModel(parent), m_db(db), m_settings(settings)
{
    QSqlQuery q = db->run(u"SELECT id, url, path, size, state, finished FROM downloads ORDER BY finished DESC LIMIT 300"_s);
    while (q.next()) {
        Item i;
        i.id = q.value(0).toInt();
        i.url = QUrl(q.value(1).toString());
        i.path = q.value(2).toString();
        i.received = i.total = q.value(3).toLongLong();
        i.state = q.value(4).toString();
        i.time = QDateTime::fromMSecsSinceEpoch(q.value(5).toLongLong());
        if (i.state == u"unconfirmed")
            i.warning = tr("This file was never confirmed.");
        m_items.append(i);
        m_nextId = qMax(m_nextId, i.id + 1);
    }
}

QHash<int, QByteArray> Downloads::roleNames() const
{
    return {{IdRole, "downloadId"}, {NameRole, "name"}, {UrlRole, "url"}, {PathRole, "path"}, {StateRole, "status"},
            {ReceivedRole, "received"}, {TotalRole, "total"}, {SpeedRole, "speed"}, {WarningRole, "warning"},
            {ErrorRole, "error"}, {TimeRole, "time"}, {ExistsRole, "exists"}};
}

QVariant Downloads::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return {};
    const Item &i = m_items[index.row()];
    switch (role) {
    case IdRole: return i.id;
    case NameRole: return QFileInfo(i.path).fileName();
    case UrlRole: return i.url;
    case PathRole: return i.path;
    case StateRole: return i.state;
    case ReceivedRole: return double(i.received);
    case TotalRole: return double(i.total);
    case SpeedRole: return i.speed;
    case WarningRole: return i.warning;
    case ErrorRole: return i.error;
    case TimeRole: return i.time;
    case ExistsRole: return QFile::exists(i.diskPath());
    }
    return {};
}

bool Downloads::isRisky(const QString &fileName)
{
    static const QStringList risky = {
        u"sh"_s, u"bash"_s, u"run"_s, u"bin"_s, u"appimage"_s, u"desktop"_s, u"py"_s, u"pl"_s, u"rb"_s, u"jar"_s,
        u"deb"_s, u"rpm"_s, u"flatpakref"_s, u"exe"_s, u"msi"_s, u"bat"_s, u"cmd"_s, u"com"_s, u"scr"_s, u"vbs"_s,
        u"ps1"_s, u"lnk"_s, u"js"_s, u"docm"_s, u"xlsm"_s, u"pptm"_s};
    return risky.contains(QFileInfo(fileName).suffix().toLower());
}

QString Downloads::safeName(const QString &suggested)
{
    // Only the last part, no control characters, nothing hidden, no trick
    // characters that reverse how the name is shown.
    QString name = suggested.section(u'/', -1);
    name.removeIf([](QChar c) { return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format; });
    while (name.startsWith(u'.'))
        name.remove(0, 1);
    name = name.trimmed();
    if (name.isEmpty())
        name = u"download"_s;
    if (name.toUtf8().size() > 200) {
        const QString suffix = QFileInfo(name).suffix().left(20);
        while (name.toUtf8().size() > 175)
            name.chop(1);
        if (!suffix.isEmpty())
            name += u'.' + suffix;
    }
    return name;
}

QString Downloads::freeName(const QString &dir, const QString &name)
{
    const auto taken = [&](const QString &n) {
        return QFile::exists(dir + u'/' + n) || QFile::exists(dir + u'/' + n + kSuffix);
    };
    if (!taken(name))
        return name;
    const qsizetype dot = name.indexOf(u'.', 1);
    const QString base = dot < 0 ? name : name.left(dot), rest = dot < 0 ? QString() : name.mid(dot);
    for (int n = 1;; ++n)
        if (const QString next = u"%1 (%2)%3"_s.arg(base).arg(n).arg(rest); !taken(next))
            return next;
}

int Downloads::rowOf(int id) const
{
    for (int i = 0; i < m_items.size(); ++i)
        if (m_items[i].id == id)
            return i;
    return -1;
}

void Downloads::touch(int row)
{
    Q_EMIT dataChanged(index(row), index(row));
    Q_EMIT progressChanged();
}

int Downloads::active() const
{
    return int(std::count_if(m_items.begin(), m_items.end(),
                             [](const Item &i) { return i.state == u"running" || i.state == u"paused"; }));
}

double Downloads::progress() const
{
    double got = 0, all = 0;
    for (const Item &i : m_items)
        if (i.state == u"running" && i.total > 0) {
            got += double(i.received);
            all += double(i.total);
        }
    return all > 0 ? got / all : 0;
}

void Downloads::start(Request *request, QObject *view, bool isPrivate)
{
    QString dir = m_settings->text(u"downloadDir"_s);
    if (!QDir().mkpath(dir) || !QFileInfo(dir).isWritable()) {
        dir = Settings::defaults().value(u"downloadDir"_s).toString();
        QDir().mkpath(dir);
    }
    Item i;
    i.id = m_nextId++;
    i.url = request->url();
    const QString name = freeName(dir, safeName(request->suggestedFileName()));
    i.path = dir + u'/' + name;
    i.state = u"running"_s;
    i.time = QDateTime::currentDateTime();
    i.isPrivate = isPrivate;
    i.request = request;
    i.view = view;
    if (m_settings->flag(u"warnUnsafeDownloads"_s)) {
        if (isRisky(name))
            i.warning = tr("This kind of file can run programs on your computer.");
        else if (i.url.scheme() == u"http")
            i.warning = tr("This file came over an unencrypted connection and could have been altered.");
    }
    request->setDownloadDirectory(dir);
    request->setDownloadFileName(QFileInfo(i.diskPath()).fileName());

    beginInsertRows({}, 0, 0);
    m_items.prepend(i);
    endInsertRows();
    connect(request, &Request::receivedBytesChanged, this, [this, id = i.id] { progressed(id); });
    connect(request, &Request::stateChanged, this, [this, id = i.id] { stateChanged(id); });
    connect(request, &Request::isPausedChanged, this, [this, id = i.id] { stateChanged(id); });
    request->accept();
    Q_EMIT activeChanged();
    Q_EMIT started(name);
}

void Downloads::progressed(int id)
{
    const int row = rowOf(id);
    if (row < 0 || !m_items[row].request)
        return;
    Item &i = m_items[row];
    i.received = i.request->receivedBytes();
    i.total = i.request->totalBytes();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - i.markTime < 500)
        return;
    if (i.markTime)
        i.speed = double(i.received - i.markBytes) * 1000 / double(now - i.markTime);
    i.markTime = now;
    i.markBytes = i.received;
    touch(row);
}

void Downloads::stateChanged(int id)
{
    const int row = rowOf(id);
    if (row < 0 || !m_items[row].request)
        return;
    Item &i = m_items[row];
    const Request *r = i.request;
    i.received = r->receivedBytes();
    if (r->totalBytes() > 0)
        i.total = r->totalBytes();
    switch (r->state()) {
    case Request::DownloadCompleted:
        i.state = i.warning.isEmpty() ? u"done"_s : u"unconfirmed"_s;
        i.total = i.received;
        break;
    case Request::DownloadCancelled: i.state = u"cancelled"_s; break;
    case Request::DownloadInterrupted:
        i.state = u"failed"_s;
        i.error = r->interruptReasonString();
        break;
    default: i.state = r->isPaused() ? u"paused"_s : u"running"_s;
    }
    i.speed = 0;
    if (r->isFinished()) {
        i.time = QDateTime::currentDateTime();
        i.request = nullptr;
        store(i);
        Q_EMIT finished(id, QFileInfo(i.path).fileName(), i.state);
    }
    touch(row);
    Q_EMIT activeChanged();
}

void Downloads::store(const Item &i)
{
    if (!i.isPrivate)
        m_db->run(u"INSERT OR REPLACE INTO downloads VALUES(?,?,?,?,?,?)"_s,
                  {i.id, i.url.toString(QUrl::RemoveUserInfo), i.path, i.received, i.state, i.time.toMSecsSinceEpoch()});
}

bool Downloads::isDownloading(QObject *view) const
{
    return view && std::any_of(m_items.begin(), m_items.end(), [&](const Item &i) {
        return i.view == view && (i.state == u"running" || i.state == u"paused");
    });
}

void Downloads::pause(int id)
{
    if (const int row = rowOf(id); row >= 0 && m_items[row].request)
        m_items[row].request->pause();
}

void Downloads::resume(int id)
{
    if (const int row = rowOf(id); row >= 0 && m_items[row].request)
        m_items[row].request->resume();
}

void Downloads::cancel(int id)
{
    if (const int row = rowOf(id); row >= 0 && m_items[row].request)
        m_items[row].request->cancel();
}

void Downloads::keep(int id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items[row].state != u"unconfirmed")
        return;
    Item &i = m_items[row];
    const QString from = i.path + kSuffix;
    const QFileInfo target(i.path);
    if (target.exists())
        i.path = target.path() + u'/' + freeName(target.path(), target.fileName());
    if (QFile::rename(from, i.path)) {
        i.state = u"done"_s;
        i.warning.clear();
    } else {
        i.state = u"failed"_s;
        i.error = tr("The file is no longer there.");
        i.warning.clear();
    }
    store(i);
    touch(row);
}

void Downloads::discard(int id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items[row].state != u"unconfirmed")
        return;
    QFile::remove(m_items[row].path + kSuffix);
    removeEntry(id);
}

void Downloads::open(int id) const
{
    const int row = rowOf(id);
    if (row >= 0 && m_items[row].state == u"done" && QFile::exists(m_items[row].path))
        Graphics::openExternally(QUrl::fromLocalFile(m_items[row].path));
}

void Downloads::showInFolder(int id) const
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    const QString path = m_items[row].diskPath();
    // Ask the file manager to select the file; open the folder if it cannot.
    bool shown = false;
#if defined(AETHER_HAS_DBUS)
    QDBusMessage call = QDBusMessage::createMethodCall(u"org.freedesktop.FileManager1"_s, u"/org/freedesktop/FileManager1"_s,
                                                       u"org.freedesktop.FileManager1"_s, u"ShowItems"_s);
    call << QStringList{QUrl::fromLocalFile(path).toString()} << QString();
    shown = QFile::exists(path) && QDBusConnection::sessionBus().call(call, QDBus::Block, 1500).type() == QDBusMessage::ReplyMessage;
#elif defined(Q_OS_WIN)
    // Explorer wants the quotes around the path only, so Qt must not add its own.
    QProcess explorer;
    explorer.setProgram(u"explorer.exe"_s);
    explorer.setNativeArguments(u"/select,\""_s + QDir::toNativeSeparators(path) + u'"');
    shown = QFile::exists(path) && explorer.startDetached();
#elif defined(Q_OS_MACOS)
    shown = QFile::exists(path) && QProcess::startDetached(u"/usr/bin/open"_s, {u"-R"_s, path});
#endif
    if (!shown)
        Graphics::openExternally(QUrl::fromLocalFile(QFileInfo(path).path()));
}

void Downloads::removeEntry(int id)
{
    const int row = rowOf(id);
    if (row < 0 || m_items[row].request)
        return;
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    endRemoveRows();
    m_db->run(u"DELETE FROM downloads WHERE id=?"_s, {id});
    Q_EMIT activeChanged();
}

void Downloads::clearFinished()
{
    for (int i = int(m_items.size()) - 1; i >= 0; --i)
        if (!m_items[i].request && m_items[i].state != u"unconfirmed")
            removeEntry(m_items[i].id);
}
