// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "App.h"
#include "SingleInstance.h"
#include "platform/Graphics.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QProcess>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QSocketNotifier>
#include <QTimer>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include <csignal>
#include <cstdio>
#include <cstring>
#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

namespace {
// Counts starts that did not last. After two in a row the graphics card is the
// likely reason, so the next start does without it.
class StartGuard
{
public:
    explicit StartGuard(const QString &dir) : m_path(dir + u"/starting")
    {
        QDir().mkpath(dir);
        QFile f(m_path);
        if (f.open(QIODevice::ReadOnly))
            m_failed = f.readAll().trimmed().toInt();
        f.close();
        if (f.open(QIODevice::WriteOnly))
            f.write(QByteArray::number(m_failed + 1));
    }
    bool suspicious() const { return m_failed >= 2; }
    void healthy() const { QFile::remove(m_path); }

private:
    QString m_path;
    int m_failed = 0;
};

#ifdef Q_OS_UNIX
// Logging out and Ctrl+C end the browser like closing it does, so that the
// session is saved and does not count as a crash.
int s_signalPipe[2] = {-1, -1};
void onSignal(int)
{
    const char one = 1;
    [[maybe_unused]] const auto n = write(s_signalPipe[1], &one, 1);
}
#endif
}

// macOS hands over addresses as events instead of arguments.
class Opener : public QObject
{
public:
    explicit Opener(App *app) : m_app(app) {}
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::FileOpen)
            return QObject::eventFilter(o, e);
        LaunchRequest request;
        request.urls = {static_cast<QFileOpenEvent *>(e)->url().toString()};
        m_app->handle(request);
        return true;
    }

private:
    App *m_app;
};

int main(int argc, char *argv[])
{
    // Answered before anything graphical is started.
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], "--version") || !std::strcmp(argv[i], "-v")) {
            std::printf("AETHER %s (Qt %s)\n", AETHER_VERSION, qVersion());
            return 0;
        }

    QCoreApplication::setApplicationName(u"aether"_s);
    QCoreApplication::setApplicationVersion(QStringLiteral(AETHER_VERSION));
    QGuiApplication::setApplicationDisplayName(u"AETHER"_s);
    // Flatpak gives the desktop file the name of the application there.
    QGuiApplication::setDesktopFileName(qEnvironmentVariable("FLATPAK_ID", u"aether-browser"_s));

#ifdef Q_OS_UNIX
    if (geteuid() == 0) {
        std::fputs("AETHER does not run as root: Chromium's sandbox would not work.\n", stderr);
        return 1;
    }
#endif

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    bool safeGraphics = !App::launchOption(u"hardwareAcceleration"_s);
    for (int i = 1; i < argc; ++i)
        safeGraphics |= !std::strcmp(argv[i], "--safe-graphics");
    // A second start only forwards; it must not count as a failed one.
    SingleInstance *instance = nullptr;
    if (!safeGraphics) {
        QFile f(dataDir + u"/starting");
        if (f.open(QIODevice::ReadOnly) && f.readAll().trimmed().toInt() >= 2)
            safeGraphics = true;
    }
    if (safeGraphics) {
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", qgetenv("QTWEBENGINE_CHROMIUM_FLAGS") + " --disable-gpu");
    }
    // The engine has HTTP/3 but leaves it off.
    if (App::launchOption(u"http3"_s))
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", qgetenv("QTWEBENGINE_CHROMIUM_FLAGS") + " --enable-quic");
    Graphics::leaveIdleCardAsleep();

    QtWebEngineQuick::initialize();
    // Panels are translucent, which needs an alpha channel from the start.
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon::fromTheme(u"aether-browser"_s, QIcon(u":/aether-browser.svg"_s)));
    app.setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle(u"Basic"_s);

    QCommandLineParser parser;
    parser.setApplicationDescription(u"AETHER, a privacy-first web browser"_s);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions({
        {u"private"_s, u"Open a private window."_s},
        {u"new-window"_s, u"Open a new window."_s},
        {u"profile"_s, u"Open a window that uses this browser profile; it is created if needed."_s, u"name"_s},
        {u"workspace"_s, u"Go to this workspace."_s, u"name"_s},
        {u"safe-graphics"_s, u"Start without the graphics card."_s},
    });
    parser.addPositionalArgument(u"urls"_s, u"Addresses, files or search terms to open."_s, u"[urls...]"_s);
    parser.process(app);

    LaunchRequest request;
    request.profile = parser.value(u"profile"_s).toLower();
    request.workspace = parser.value(u"workspace"_s);
    request.newWindow = parser.isSet(u"new-window"_s);
    request.isPrivate = parser.isSet(u"private"_s);
    for (const QString &arg : parser.positionalArguments())
        request.urls.append(QFileInfo::exists(arg) ? QFileInfo(arg).absoluteFilePath() : arg);

    instance = new SingleInstance(dataDir, &app);
    if (instance->forward(request.toJson()))
        return 0;
    if (!instance->listen())
        qWarning("Other starts cannot reach this instance.");

    const StartGuard guard(dataDir);
    int code = 1;
    {
        App browser(safeGraphics);
        Opener opener(&browser);
        app.installEventFilter(&opener);
        QObject::connect(instance, &SingleInstance::received, &browser,
                         [&browser](const QByteArray &m) { browser.handle(LaunchRequest::fromJson(m)); });
        QObject::connect(&app, &QGuiApplication::commitDataRequest, &browser, [&browser] { browser.quit(); });
#ifdef Q_OS_UNIX
        if (pipe(s_signalPipe) == 0) {
            for (const int end : s_signalPipe) {
                fcntl(end, F_SETFD, FD_CLOEXEC);
                fcntl(end, F_SETFL, O_NONBLOCK);
            }
            auto *quitting = new QSocketNotifier(s_signalPipe[0], QSocketNotifier::Read, &app);
            QObject::connect(quitting, &QSocketNotifier::activated, &browser, [&browser, quitting] {
                quitting->setEnabled(false);
                browser.quit();
            });
            for (const int s : {SIGTERM, SIGINT, SIGHUP})
                std::signal(s, onSignal);
        }
#endif
        if (browser.start(request)) {
            QTimer::singleShot(15000, &app, [&guard] { guard.healthy(); });
            code = app.exec();
            guard.healthy();
        }
    }
    delete instance;
    if (app.property("aetherRestart").toBool())
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
    return code;
}
