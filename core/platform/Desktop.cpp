// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Desktop.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QProcess>
#include <QRegularExpression>
#include <QtConcurrentRun>
#ifdef AETHER_HAS_DBUS
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#else
class QDBusVariant {};
#endif

using namespace Qt::StringLiterals;

namespace {
// Where wallpaper programs note what they show. The note changed last wins.
constexpr const char *kNotes[] = {
    ".local/state/mono-wall/state.json", ".cache/noctalia/wallpapers.json", ".local/state/caelestia/wallpaper/path.txt",
    ".config/hypr/hyprpaper.conf", ".config/waypaper/config.ini", ".cache/wal/wal", ".fehbg", ".config/wpaperd/config.toml",
    ".config/plasma-org.kde.plasma.desktop-appletsrc"};
constexpr const char *kFolders[] = {".cache/swww", ".cache/awww"}; // one file per screen

struct Found {
    QString picture;
    QStringList watch;
};

Found look(const QString &home)
{
    Found out;
    QFileInfoList notes;
    for (const char *n : kNotes)
        notes.append(QFileInfo(home + u'/' + QLatin1StringView(n)));
    for (const char *f : kFolders)
        notes += QDir(home + u'/' + QLatin1StringView(f)).entryInfoList(QDir::Files);
    notes.removeIf([](const QFileInfo &i) { return !i.isFile() || i.size() > 2 * 1024 * 1024; });
    std::sort(notes.begin(), notes.end(), [](const QFileInfo &a, const QFileInfo &b) { return a.lastModified() > b.lastModified(); });
    for (const QFileInfo &i : std::as_const(notes)) {
        QFile f(i.filePath());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString picture = Desktop::pictureIn(QString::fromUtf8(f.readAll()), home);
        out.watch << i.filePath() << i.absolutePath();
        if (out.picture.isEmpty())
            out.picture = picture;
    }
    // GNOME and its relatives keep it in their settings.
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    if (home == QDir::homePath() && (desktop.contains(u"gnome") || desktop.contains(u"unity") || desktop.contains(u"cinnamon") || desktop.contains(u"budgie"))) {
        const QString schema = desktop.contains(u"cinnamon") ? u"org.cinnamon.desktop.background"_s : u"org.gnome.desktop.background"_s;
        QProcess p;
        p.start(u"gsettings"_s, {u"get"_s, schema, u"picture-uri"_s});
        if (p.waitForFinished(1500))
            if (const QString picture = Desktop::pictureIn(QString::fromUtf8(p.readAllStandardOutput()), home); !picture.isEmpty())
                out.picture = picture;
    }
    return out;
}
}

Desktop::Desktop(const QString &home, QObject *parent) : QObject(parent), m_home(home)
{
    m_palette = {QColor(0x8b5cf6), QColor(0x0c0c10), QColor(0xe9e8f0)};
    m_soon.setSingleShot(true);
    m_soon.setInterval(400); // programs write their notes in several steps
    connect(&m_soon, &QTimer::timeout, this, &Desktop::refresh);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_soon, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_soon, qOverload<>(&QTimer::start));
    askPortal();
}

QString Desktop::pictureIn(const QString &text, const QString &home)
{
    static const QRegularExpression path(u"(file://)?((?:~|/)[^\"'\\n\\r\\x{0}<>|*]*?\\.(?:jpe?g|png|webp|avif|bmp|jxl))(?![\\w.])"_s, QRegularExpression::CaseInsensitiveOption);
    for (auto it = path.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        QString p = m.captured(2);
        if (!m.captured(1).isEmpty())
            p = QUrl::fromPercentEncoding(p.toUtf8());
        if (p.startsWith(u"~/"))
            p = home + p.sliced(1);
        if (QFileInfo(p).isFile())
            return p;
    }
    return {};
}

Desktop::Palette Desktop::paletteOf(const QImage &picture)
{
    const QImage image = picture.scaled(96, 96, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    struct Bin { double weight = 0, s = 0, v = 0, x = 0, y = 0; } bins[24];
    double x = 0, y = 0, all = 0;
    for (int row = 0; row < image.height(); ++row) {
        const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(row));
        for (int i = 0; i < image.width(); ++i) {
            float h, s, v;
            QColor(line[i]).getHsvF(&h, &s, &v);
            if (h < 0)
                continue;
            // Strong colours count, but not specks in the dark.
            const double w = double(s) * s * v, a = double(h) * 2 * M_PI;
            Bin &b = bins[int(h * 23.999f)];
            b.weight += w;
            b.s += w * s;
            b.v += w * v;
            b.x += w * std::cos(a);
            b.y += w * std::sin(a);
            const double soft = double(s) * v;
            x += soft * std::cos(a);
            y += soft * std::sin(a);
            all += soft;
        }
    }
    const auto hue = [](double cx, double cy) { const double a = std::atan2(cy, cx) / (2 * M_PI); return float(a < 0 ? a + 1 : a); };
    const Bin *best = std::max_element(std::begin(bins), std::end(bins), [](const Bin &a, const Bin &b) { return a.weight < b.weight; });
    if (best->weight < 20 || all <= 0) // a grey picture
        return {QColor(0x9aa7bd), QColor(0x0d0e10), QColor(0xebecef)};
    const float h = hue(best->x, best->y), around = hue(x, y);
    const auto between = [](double low, double value, double high) { return float(std::clamp(value, low, high)); };
    return {QColor::fromHsvF(h, between(0.45, best->s / best->weight, 0.78), between(0.74, best->v / best->weight * 1.15, 0.96)),
            QColor::fromHsvF(around, between(0.12, all / (96 * 96) * 1.2, 0.5), 0.066f), QColor::fromHsvF(around, 0.045f, 0.945f)};
}

void Desktop::refresh()
{
    if (m_busy) {
        m_soon.start();
        return;
    }
    m_busy = true;
    struct Result { Found found; qint64 stamp; Palette palette; bool same; };
    QtConcurrent::run([home = m_home, was = m_wallpaper, stamp = m_stamp, palette = m_palette] {
        Result r{look(home), 0, palette, false};
        r.stamp = r.found.picture.isEmpty() ? 0 : QFileInfo(r.found.picture).lastModified().toMSecsSinceEpoch();
        r.same = r.found.picture == was && r.stamp == stamp;
        if (!r.same && !r.found.picture.isEmpty()) {
            QImageReader reader(r.found.picture);
            if (const QSize s = reader.size(); s.isValid())
                reader.setScaledSize(s.scaled(256, 256, Qt::KeepAspectRatio));
            if (const QImage image = reader.read(); !image.isNull())
                r.palette = paletteOf(image);
            else
                r.found.picture.clear();
        }
        return r;
    }).then(this, [this](const Result &r) {
        m_busy = false;
        if (!r.found.watch.isEmpty()) // a file that was replaced has to be watched anew
            m_watcher.addPaths(r.found.watch);
        if (r.same)
            return;
        m_wallpaper = r.found.picture;
        m_stamp = r.stamp;
        m_palette = r.palette;
        ++m_revision;
        Q_EMIT changed();
    });
}

void Desktop::take(const QString &key, const QVariant &value)
{
    if (key == u"color-scheme") {
        m_dark = value.toUInt() != 2; // 1 dark, 2 light, 0 no wish
    } else if (key == u"accent-color") {
#ifdef AETHER_HAS_DBUS
        double r = -1, g = -1, b = -1;
        if (value.canConvert<QDBusArgument>()) {
            const auto a = value.value<QDBusArgument>();
            a.beginStructure();
            a >> r >> g >> b;
            a.endStructure();
        }
        const auto ok = [](double c) { return c >= 0 && c <= 1; };
        m_systemAccent = ok(r) && ok(g) && ok(b) ? QColor::fromRgbF(float(r), float(g), float(b)) : QColor();
#endif
    } else {
        return;
    }
    Q_EMIT changed();
}

void Desktop::askPortal()
{
#ifdef AETHER_HAS_DBUS
    const QString service = u"org.freedesktop.portal.Desktop"_s, path = u"/org/freedesktop/portal/desktop"_s,
                  settings = u"org.freedesktop.portal.Settings"_s, group = u"org.freedesktop.appearance"_s;
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    bus.connect(service, path, settings, u"SettingChanged"_s, this, SLOT(settingChanged(QString, QString, QDBusVariant)));
    for (const QString &key : {u"color-scheme"_s, u"accent-color"_s}) {
        QDBusMessage ask = QDBusMessage::createMethodCall(service, path, settings, u"ReadOne"_s);
        ask << group << key;
        auto *w = new QDBusPendingCallWatcher(bus.asyncCall(ask, 3000), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, [this, key, w] {
            const QDBusPendingReply<QDBusVariant> reply = *w;
            w->deleteLater();
            if (reply.isValid())
                take(key, reply.value().variant());
        });
    }
#endif
}

void Desktop::settingChanged(const QString &group, const QString &key, const QDBusVariant &value)
{
#ifdef AETHER_HAS_DBUS
    if (group == u"org.freedesktop.appearance")
        take(key, value.variant());
#else
    Q_UNUSED(group) Q_UNUSED(key) Q_UNUSED(value)
#endif
}
