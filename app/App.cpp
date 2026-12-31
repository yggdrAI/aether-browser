// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "App.h"

#include "CornerCutter.h"
#include "IconProvider.h"
#include "Notifier.h"
#include "browser/AddressResolver.h"
#include "browser/BrowserWindow.h"
#include "browser/Library.h"
#include "browser/Profiles.h"
#include "browser/Shortcuts.h"
#include "browser/Suggestions.h"
#include "browser/Workspaces.h"
#include "downloads/Downloads.h"
#include "performance/ResourceMonitor.h"
#include "performance/SuspensionPolicy.h"
#include "privacy/FilterLists.h"
#include "privacy/Permissions.h"
#include "privacy/Shield.h"
#include "privacy/SiteRules.h"
#include "storage/Database.h"
#include "storage/Settings.h"

#include <cstdio>
#include <QClipboard>
#include "platform/Graphics.h"
#include "platform/Network.h"
#include "platform/Updates.h"
#include "platform/Vault.h"
#include "browser/Assistant.h"
#include "BackdropProvider.h"
#include "browser/Importer.h"
#include "platform/Desktop.h"
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlComponent>
#include <QStandardPaths>
#include <QStyleHints>
#include <QAccessibilityHints>
#include <QImage>
#include <QRegularExpression>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

using namespace Qt::StringLiterals;

QByteArray LaunchRequest::toJson() const
{
    return QJsonDocument(QJsonObject{{u"urls"_s, QJsonArray::fromStringList(urls)}, {u"profile"_s, profile},
                                     {u"workspace"_s, workspace}, {u"newWindow"_s, newWindow}, {u"private"_s, isPrivate}})
        .toJson(QJsonDocument::Compact);
}

LaunchRequest LaunchRequest::fromJson(const QByteArray &json)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    LaunchRequest r;
    for (const QJsonValue &v : o[u"urls"_s].toArray())
        r.urls.append(v.toString());
    r.profile = o[u"profile"_s].toString();
    r.workspace = o[u"workspace"_s].toString();
    r.newWindow = o[u"newWindow"_s].toBool();
    r.isPrivate = o[u"private"_s].toBool();
    return r;
}

App::App(bool safeGraphics, QObject *parent)
    : QObject(parent), m_safeGraphics(safeGraphics),
      m_dataDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)),
      m_cacheDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
{
    QDir().mkpath(m_dataDir);
    QDir().mkpath(m_cacheDir);
    // Nobody else on this computer may read the browser's data.
    for (const QString &dir : {m_dataDir, m_cacheDir})
        QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    m_db = std::make_unique<Database>(m_dataDir + u"/aether.sqlite");
    m_settings = new Settings(m_db.get(), this);
    m_workspaces = new Workspaces(m_db.get(), this);
    m_rules = new SiteRules(m_db.get(), this);
    m_lists = new FilterLists(m_db.get(), m_settings, m_dataDir, m_cacheDir, this);
    m_shield = new Shield(m_db.get(), m_settings, m_rules, m_lists, this);
    m_permissions = new Permissions(m_db.get(), m_settings, this);
    m_downloads = new Downloads(m_db.get(), m_settings, this);
    m_library = new Library(m_db.get(), m_settings, this);
    m_address = new AddressResolver(m_settings, this);
    m_shortcuts = new Shortcuts(m_settings, this);
    m_resources = new ResourceMonitor(this);
    m_suspension = new SuspensionPolicy(m_settings, this);
    m_notifier = new Notifier(this);
    m_profiles = new Profiles(m_settings, m_shield, m_downloads, m_permissions, m_dataDir, m_cacheDir, this);

    connect(m_profiles, &Profiles::notificationRequested, m_notifier, &Notifier::showWeb);
    connect(m_lists, &FilterLists::updateFailed, this, [this](const QString &title, const QString &reason) {
        Q_EMIT message(tr("“%1” could not be updated: %2").arg(title, reason), u"warning"_s);
    });
    connect(m_downloads, &Downloads::finished, this, [this](int, const QString &name, const QString &state) {
        if (state == u"done" && m_settings->flag(u"notifyDownloads"_s) && !QGuiApplication::focusWindow())
            m_notifier->show(tr("Download finished"), name);
    });

    m_suggestions = new Suggestions(m_settings, this);
    m_dns = new DnsGuard(m_settings, this);
    m_vault = new Vault(this);
    m_updates = new Updates(m_settings, QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/updates", this);
    m_updates->startDaily();
    m_assistant = new Assistant(m_settings, m_vault, this);
    m_importer = new Importer(m_library, QDir::homePath(), this);
    m_importer->connectTo(m_vault, m_profiles);
    m_desktop = new Desktop(QDir::homePath(), this);
    // Cookies of trackers whose sites were never visited serve nobody here.
    m_purgeTimer.setInterval(60 * 60 * 1000);
    const auto purge = [this] {
        if (m_settings->flag(u"purgeTrackers"_s))
            m_profiles->purgeCookies([this](const QString &d) { return m_shield->isTracker(d) && !m_library->knowsDomain(d); });
    };
    connect(&m_purgeTimer, &QTimer::timeout, this, purge);
    QTimer::singleShot(60 * 1000, this, purge);
    m_purgeTimer.start();

    m_sessionTimer.setSingleShot(true);
    m_sessionTimer.setInterval(1500);
    connect(&m_sessionTimer, &QTimer::timeout, this, &App::saveSession);
}

App::~App()
{
    // Views must go before the profiles they use.
    for (Window &w : m_windows) {
        if (w.window) // glass must not look at a window that is going away
            QMetaObject::invokeMethod(w.window.data(), "dropGlass");
        delete w.window.data();
    }
    m_windows.clear();
    m_windowComponent.reset();
    m_engine.reset();
    delete m_profiles;
    m_shield->flush();
    const QList<QObject *> rest = children();
    for (auto it = rest.crbegin(); it != rest.crend(); ++it)
        delete *it;
}

QString App::version() const { return QStringLiteral(AETHER_VERSION); }
QString App::securityPatches() const { return QString::fromLatin1(qWebEngineChromiumSecurityPatchVersion()); }

QString App::chromiumVersion() const { return QString::fromLatin1(qWebEngineChromiumVersion()); }
QString App::qtVersion() const { return QString::fromLatin1(qVersion()); }

void App::tracePage(const QUrl &url, const QString &timings) const
{
    if (tracing()) {
        std::printf("AETHER_PAGE %s %s\n", qPrintable(url.toString()), qPrintable(timings));
        std::fflush(stdout);
    }
}

QString App::graphicsApi() const
{
    switch (QQuickWindow::graphicsApi()) {
    case QSGRendererInterface::OpenGL: return u"OpenGL"_s;
    case QSGRendererInterface::Vulkan: return u"Vulkan"_s;
    case QSGRendererInterface::Software: return u"Software"_s;
    default: return u"Other"_s;
    }
}

bool App::retryWithSystemDns(const QUrl &url) { return m_dns->tryWithoutEncryption(url.host()); }

QVariantList App::dnsProviders() const
{
    QVariantList out;
    for (const auto &p : Network::dnsProviders())
        out.append(QVariantMap{{u"value"_s, QString::fromLatin1(p.id)}, {u"label"_s, QString::fromLatin1(p.name)},
                               {u"note"_s, tr(p.note)}});
    return out;
}

QString App::launchOptionsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + u"/launch.json";
}

bool App::launchOption(const QString &name)
{
    QFile f(launchOptionsPath());
    if (!f.open(QIODevice::ReadOnly))
        return true;
    return QJsonDocument::fromJson(f.readAll()).object()[name].toBool(true);
}

void App::setLaunchOption(const QString &name, bool on)
{
    QJsonObject all;
    QFile f(launchOptionsPath());
    if (f.open(QIODevice::ReadOnly))
        all = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    all[name] = on;
    if (f.open(QIODevice::WriteOnly))
        f.write(QJsonDocument(all).toJson());
    f.close();
    Q_EMIT launchOptionsChanged();
}

void App::registerTypes()
{
    const char *uri = "Aether.Core";
    qmlRegisterSingletonInstance(uri, 1, 0, "App", this);
    qmlRegisterSingletonInstance(uri, 1, 0, "Prefs", m_settings);
    qmlRegisterSingletonInstance(uri, 1, 0, "Workspaces", m_workspaces);
    qmlRegisterSingletonInstance(uri, 1, 0, "SiteRules", m_rules);
    qmlRegisterSingletonInstance(uri, 1, 0, "FilterLists", m_lists);
    qmlRegisterSingletonInstance(uri, 1, 0, "Shield", m_shield);
    qmlRegisterSingletonInstance(uri, 1, 0, "Permissions", m_permissions);
    qmlRegisterSingletonInstance(uri, 1, 0, "Downloads", m_downloads);
    qmlRegisterSingletonInstance(uri, 1, 0, "Library", m_library);
    qmlRegisterSingletonInstance(uri, 1, 0, "Address", m_address);
    qmlRegisterSingletonInstance(uri, 1, 0, "Shortcuts", m_shortcuts);
    qmlRegisterSingletonInstance(uri, 1, 0, "Resources", m_resources);
    qmlRegisterSingletonInstance(uri, 1, 0, "Suspension", m_suspension);
    qmlRegisterSingletonInstance(uri, 1, 0, "Profiles", m_profiles);
    qmlRegisterSingletonInstance(uri, 1, 0, "Vault", m_vault);
    qmlRegisterSingletonInstance(uri, 1, 0, "Suggestions", m_suggestions);
    qmlRegisterSingletonInstance(uri, 1, 0, "Updates", m_updates);
    qmlRegisterSingletonInstance(uri, 1, 0, "Assistant", m_assistant);
    qmlRegisterSingletonInstance(uri, 1, 0, "Importer", m_importer);
    qmlRegisterSingletonInstance(uri, 1, 0, "Desktop", m_desktop);
    qmlRegisterType<CornerCutter>(uri, 1, 0, "CornerCutter");
    qmlRegisterType<WorkspaceTabs>(uri, 1, 0, "WorkspaceTabs");
    qmlRegisterUncreatableType<BrowserWindow>(uri, 1, 0, "BrowserWindow", u"made by App"_s);
    qmlRegisterUncreatableType<TabModel>(uri, 1, 0, "TabModel", u"made by BrowserWindow"_s);
}

void App::trace(const char *what) const
{
    // Milliseconds since the process was started, for scripts/benchmark.py.
    static const bool on = qEnvironmentVariableIsSet("AETHER_TRACE");
    if (!on)
        return;
#ifdef Q_OS_LINUX
    QFile stat(u"/proc/self/stat"_s), uptime(u"/proc/uptime"_s);
    if (!stat.open(QIODevice::ReadOnly) || !uptime.open(QIODevice::ReadOnly))
        return;
    const QByteArray s = stat.readAll();
    const double started = s.sliced(s.lastIndexOf(')') + 2).split(' ').value(19).toDouble() / 100.0;
    const double now = uptime.readAll().split(' ').value(0).toDouble();
    fprintf(stderr, "AETHER_TRACE %s %.0f\n", what, (now - started) * 1000);
#else
    Q_UNUSED(what)
#endif
}

bool App::start(const LaunchRequest &request)
{
    m_dns->start(); // before the first page asks for a name
    trace("core-ready");
    registerTypes();
    m_engine = std::make_unique<QQmlApplicationEngine>();
    m_engine->addImageProvider(u"lucide"_s, new IconProvider);
    m_engine->addImageProvider(u"blurred"_s, new BackdropProvider);
    m_windowComponent = std::make_unique<QQmlComponent>(m_engine.get());
    m_windowComponent->loadFromModule("Aether.UI", "BrowserWindow");
    if (m_windowComponent->isError()) {
        qCritical().noquote() << m_windowComponent->errorString();
        return false;
    }
    m_lists->start();

    // A marker that is only removed by a proper exit tells of a crash.
    const QString marker = m_dataDir + u"/running";
    m_crashedBefore = QFile::exists(marker);
    if (QFile f(marker); f.open(QIODevice::WriteOnly))
        f.close();

    const bool plain = request.urls.isEmpty() && !request.isPrivate && !request.newWindow && request.profile.isEmpty()
        && request.workspace.isEmpty();
    int restored = 0;
    if (!request.isPrivate && (m_crashedBefore || m_settings->text(u"startup"_s) == u"restore"))
        restored = restoreSession();
    if (restored && m_crashedBefore)
        QTimer::singleShot(1200, this, [this] {
            Q_EMIT message(tr("AETHER did not close properly last time. Your tabs are back."), u"info"_s);
        });
    if (!m_db->recoveredFrom().isEmpty())
        QTimer::singleShot(1500, this, [this] {
            Q_EMIT message(tr("The browser data was damaged. A copy was kept at %1").arg(m_db->recoveredFrom()), u"warning"_s);
        });
    if (!restored || !plain)
        handle(request);
    trace("window-shown");
    return !m_windows.empty();
}

void App::handle(const LaunchRequest &r)
{
    QList<QUrl> urls;
    for (const QString &u : r.urls)
        if (const QUrl url = m_address->resolve(u); !url.isEmpty())
            urls.append(url);

    Window *target = nullptr;
    if (!r.newWindow && r.profile.isEmpty())
        for (Window &w : m_windows)
            if (w.window && w.controller->isPrivate() == r.isPrivate && (!target || w.window->isActive()))
                target = &w;
    const QString workspace = r.workspace.isEmpty() ? QString() : m_workspaces->findByName(r.workspace);
    if (!target || (r.isPrivate && urls.isEmpty())) {
        if (!r.profile.isEmpty())
            m_profiles->create(r.profile); // does nothing if it is there
        openWindow(r.isPrivate, r.profile, urls.isEmpty() ? QUrl() : urls.takeFirst(), workspace);
        if (m_windows.empty())
            return;
        target = &m_windows.back();
    } else if (!workspace.isEmpty()) {
        target->controller->tabs()->setWorkspace(workspace);
        if (!target->controller->tabs()->current() && urls.isEmpty())
            target->controller->open({});
    }
    for (const QUrl &url : std::as_const(urls))
        target->controller->open(url);
    if (target->window) {
        target->window->show();
        target->window->raise();
        target->window->requestActivate();
    }
}

QObject *App::openWindow(bool isPrivate, const QString &profile, const QUrl &url, const QString &workspace)
{
    auto controller = std::make_unique<BrowserWindow>(m_workspaces, isPrivate, profile);
    if (!workspace.isEmpty())
        controller->tabs()->setWorkspace(workspace);
    else if (!isPrivate)
        for (const Window &w : m_windows)
            if (!w.controller->isPrivate() && w.window && w.window->isActive())
                controller->tabs()->setWorkspace(w.controller->tabs()->workspace());
    BrowserWindow *c = controller.get();
    if (!url.isEmpty())
        c->open(url);
    else if (m_settings->text(u"startup"_s) == u"home" && m_windows.empty() && !isPrivate)
        c->open(m_address->resolve(m_settings->text(u"homePage"_s)));
    else
        c->open({});
    connect(c->tabs(), &TabModel::changed, &m_sessionTimer, qOverload<>(&QTimer::start));

    QObject *o = m_windowComponent->createWithInitialProperties({{u"browser"_s, QVariant::fromValue(c)}});
    auto *window = qobject_cast<QQuickWindow *>(o);
    if (!window) {
        qCritical().noquote() << m_windowComponent->errorString();
        delete o;
        return nullptr;
    }
    QQmlEngine::setObjectOwnership(window, QQmlEngine::CppOwnership);
    m_windows.push_back({std::move(controller), window});
    m_sessionTimer.start();
    return window;
}

void App::windowClosed(QObject *controller)
{
    if (m_quitting)
        return;
    const auto it = std::find_if(m_windows.begin(), m_windows.end(),
                                 [&](const Window &w) { return w.controller.get() == controller; });
    if (it == m_windows.end())
        return;
    const auto normal = std::count_if(m_windows.begin(), m_windows.end(),
                                      [](const Window &w) { return !w.controller->isPrivate(); });
    // The last window: its tabs are the session, so save before they go.
    if (m_windows.size() == 1 || (normal == 1 && !it->controller->isPrivate()))
        saveSession();
    if (m_windows.size() == 1) {
        quit();
        return;
    }
    const bool wasPrivate = it->controller->isPrivate();
    const bool keepsSession = normal == 1 && !wasPrivate;
    Window gone = std::move(*it);
    m_windows.erase(it);
    if (gone.window) {
        QMetaObject::invokeMethod(gone.window.data(), "dropGlass");
        gone.window->deleteLater();
    }
    // The controller outlives the views that are bound to it.
    BrowserWindow *c = gone.controller.release();
    QTimer::singleShot(500, this, [this, c, wasPrivate] {
        const QString own = wasPrivate ? c->profileFor({}) : QString();
        delete c;
        const bool left = std::any_of(m_windows.begin(), m_windows.end(),
                                      [](const Window &w) { return w.controller->isPrivate(); });
        if (wasPrivate)
            m_profiles->end(own);
        if (wasPrivate && !left)
            m_shield->forgetPrivate();
    });
    if (keepsSession)
        m_sessionTimer.stop();
    else
        m_sessionTimer.start();
}

QList<QQuickWindow *> App::windows() const
{
    QList<QQuickWindow *> out;
    for (const Window &w : m_windows)
        if (w.window)
            out.append(w.window);
    return out;
}

QJsonArray App::sessionData() const
{
    QJsonArray windows;
    for (const Window &w : m_windows) {
        if (w.controller->isPrivate())
            continue;
        QJsonObject o = w.controller->tabs()->save([this](const QString &ws) {
            return !Workspaces::isEphemeral(m_workspaces->get(ws).value(u"profile"_s).toString());
        });
        o[u"profile"_s] = w.controller->fixedProfile();
        windows.append(o);
    }
    return windows;
}

void App::saveSession()
{
    const QJsonArray windows = sessionData();
    if (windows.isEmpty())
        return; // only private windows are left; keep the last real session
    m_db->run(u"INSERT OR REPLACE INTO session VALUES(1, ?)"_s,
              {QString::fromUtf8(QJsonDocument(windows).toJson(QJsonDocument::Compact))});
}

int App::restoreSession()
{
    return openWindows(QJsonDocument::fromJson(m_db->scalar(u"SELECT data FROM session WHERE id=1"_s).toByteArray()).array());
}

QVariantList App::savedSessions() const
{
    QVariantList out;
    QSqlQuery q = m_db->run(u"SELECT name, data, created FROM saved_sessions ORDER BY created DESC"_s);
    while (q.next()) {
        int tabs = 0;
        for (const QJsonValue &w : QJsonDocument::fromJson(q.value(1).toByteArray()).array())
            tabs += int(w[u"tabs"_s].toArray().size());
        out.append(QVariantMap{{u"name"_s, q.value(0)}, {u"tabs"_s, tabs}, {u"created"_s, q.value(2)}});
    }
    return out;
}

void App::saveSessionAs(const QString &name)
{
    const QJsonArray windows = sessionData();
    if (name.trimmed().isEmpty() || windows.isEmpty())
        return;
    m_db->run(u"INSERT OR REPLACE INTO saved_sessions VALUES(?,?,?)"_s,
              {name.trimmed(), QString::fromUtf8(QJsonDocument(windows).toJson(QJsonDocument::Compact)),
               QDateTime::currentMSecsSinceEpoch()});
    Q_EMIT sessionsChanged();
}

bool App::openSavedSession(const QString &name)
{
    const bool opened = openWindows(QJsonDocument::fromJson(
        m_db->scalar(u"SELECT data FROM saved_sessions WHERE name=?"_s, {name}).toByteArray()).array()) > 0;
    m_sessionTimer.start();
    return opened;
}

void App::deleteSavedSession(const QString &name)
{
    m_db->run(u"DELETE FROM saved_sessions WHERE name=?"_s, {name});
    Q_EMIT sessionsChanged();
}

QString App::readerScript() const
{
    QString out;
    for (const QString &name : {u":/scripts/Readability.js"_s, u":/scripts/reader.js"_s})
        if (QFile f(name); f.open(QIODevice::ReadOnly))
            out += QString::fromUtf8(f.readAll()) + u'\n';
    return u"(()=>{"_s + out + u"})()";
}

QString App::pageTool(const QString &name) const
{
    static QHash<QString, QString> known;
    if (!known.contains(name)) {
        QFile f(u":/scripts/"_s + name + u".js");
        known[name] = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    return known[name];
}

QString App::loginScript() const
{
    static const QString text = [] {
        QString all;
        for (const QString &name : {u":/scripts/login.js"_s, u":/scripts/autofill.js"_s})
            if (QFile f(name); f.open(QIODevice::ReadOnly))
                all += QString::fromUtf8(f.readAll()) + u'\n';
        return all;
    }();
    return text;
}

QString App::extensionSource(const QUrl &file) const
{
    const QString path = file.toLocalFile();
    if (QFileInfo(path).isDir())
        return QFile::exists(path + u"/manifest.json") ? path : QString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 200 * 1024 * 1024)
        return {};
    const QByteArray head = f.read(12);
    if (head.startsWith("PK"))
        return path;
    // A .crx is a .zip behind a signed header.
    if (!head.startsWith("Cr24") || head.size() < 12 || qFromLittleEndian<quint32>(head.constData() + 4) != 3)
        return {};
    if (!f.seek(12 + qint64(qFromLittleEndian<quint32>(head.constData() + 8))) || !f.peek(2).startsWith("PK"))
        return {};
    const QString out = m_dataDir + u"/unpacked-extension.zip";
    QFile zip(out);
    if (!zip.open(QIODevice::WriteOnly))
        return {};
    while (!f.atEnd())
        zip.write(f.read(1 << 20));
    return out;
}

QString App::systemLanguage() const { return QLocale::system().name().section(u'_', 0, 0); }

int App::openWindows(const QJsonArray &windows)
{
    int restored = 0;
    for (const QJsonValue &v : windows) {
        const QJsonObject o = v.toObject();
        if (o[u"tabs"_s].toArray().isEmpty())
            continue;
        auto controller = std::make_unique<BrowserWindow>(m_workspaces, false, o[u"profile"_s].toString());
        TabModel *tabs = controller->tabs();
        tabs->restore(o);
        if (m_workspaces->get(tabs->workspace()).isEmpty())
            tabs->setWorkspace(m_workspaces->idAt(0));
        if (!tabs->current())
            controller->open({});
        connect(tabs, &TabModel::changed, &m_sessionTimer, qOverload<>(&QTimer::start));
        QObject *obj = m_windowComponent->createWithInitialProperties(
            {{u"browser"_s, QVariant::fromValue(controller.get())}});
        auto *window = qobject_cast<QQuickWindow *>(obj);
        if (!window) {
            qCritical().noquote() << m_windowComponent->errorString();
            delete obj;
            continue;
        }
        QQmlEngine::setObjectOwnership(window, QQmlEngine::CppOwnership);
        m_windows.push_back({std::move(controller), window});
        ++restored;
    }
    return restored;
}

void App::copyText(const QString &text) const { QGuiApplication::clipboard()->setText(text); }

QString App::handlerFor(const QUrl &url) const
{
#ifndef Q_OS_LINUX
    Q_UNUSED(url)
    return tr("another program"); // which one, the system decides
#else
    QProcess p;
    p.start(u"xdg-mime"_s, {u"query"_s, u"default"_s, u"x-scheme-handler/"_s + url.scheme()});
    p.waitForFinished(1500);
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed().remove(u".desktop"_s);
#endif
}

void App::openExternally(const QUrl &url) const
{
    static const QStringList ours = {u"http"_s, u"https"_s, u"file"_s, u"javascript"_s, u"data"_s, u"blob"_s, u"aether"_s};
    if (!ours.contains(url.scheme()))
        Graphics::openExternally(url);
}

bool App::isDefaultBrowser() const { return handlerFor(QUrl(u"https://x"_s)) == QGuiApplication::desktopFileName(); }

void App::makeDefaultBrowser() const
{
#if defined(Q_OS_WIN)
    // Only the user can change this there; the installer has registered AETHER.
    QDesktopServices::openUrl(QUrl(u"ms-settings:defaultapps"_s));
#elif defined(Q_OS_MACOS)
    QDesktopServices::openUrl(QUrl(u"x-apple.systempreferences:com.apple.Desktop-Settings.extension"_s));
#else
    QProcess::startDetached(u"xdg-settings"_s,
                            {u"set"_s, u"default-web-browser"_s, QGuiApplication::desktopFileName() + u".desktop"});
#endif
}

static QImage cut(const QVariant &image, const QRectF &area)
{
    const QImage all = image.value<QImage>();
    return area.isEmpty() ? all : all.copy(area.toAlignedRect().intersected(all.rect()));
}

QString App::savePicture(const QVariant &image, const QRectF &area, const QString &title) const
{
    static const QRegularExpression unsafe(u"[/\\\\:*?\"<>|\\x00-\\x1f]+"_s);
    QString name = title;
    name = name.replace(unsafe, u" "_s).simplified().left(80);
    while (name.startsWith(u'.'))
        name.remove(0, 1);
    const QString path = m_settings->text(u"downloadDir"_s) + u'/' + (name.isEmpty() ? u"page"_s : name)
        + QDateTime::currentDateTime().toString(u"' 'yyyyMMdd-HHmmss-zzz'.png'"_s);
    return cut(image, area).save(path) ? path : QString();
}

void App::openFile(const QString &path) const { Graphics::openExternally(QUrl::fromLocalFile(path)); }

void App::copyPicture(const QVariant &image, const QRectF &area) const
{
    QGuiApplication::clipboard()->setImage(cut(image, area));
}

bool App::tilingDesktop() const
{
    static const bool yes = [] {
        const QString d = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        for (const char *name : {"hyprland", "sway", "river", "niri", "i3", "bspwm", "qtile", "awesome", "dwm"})
            if (d.contains(QLatin1StringView(name)))
                return true;
        return false;
    }();
    return yes;
}

bool App::reducedMotion() const
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    return QGuiApplication::styleHints()->accessibility()->motionPreference() == Qt::MotionPreference::ReducedMotion;
#else
    return false;
#endif
}

void App::setTheme(bool dark) const
{
    // Pages that support a dark appearance follow this.
    QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
}

void App::pageShown()
{
    if (std::exchange(m_firstPage, false))
        trace("first-page-loaded");
}

void App::quit()
{
    if (std::exchange(m_quitting, true))
        return;
    m_sessionTimer.stop();
    saveSession();
    m_shield->flush();
    if (m_settings->flag(u"clearOnExit"_s)) {
        m_library->clearHistory(0);
        m_profiles->clearCookies();
        m_profiles->clearCache();
        m_profiles->clearSiteDataAtNextStart();
    }
    QFile::remove(m_dataDir + u"/running");
    // Give Chromium a moment to write cookies and to finish deletions.
    for (QQuickWindow *w : windows())
        w->hide();
    QTimer::singleShot(m_settings->flag(u"clearOnExit"_s) ? 600 : 50, qApp, [] { QCoreApplication::exit(0); });
}

void App::restart()
{
    qApp->setProperty("aetherRestart", true);
    quit();
}
