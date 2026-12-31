// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

#include <memory>

class AddressResolver;
class BrowserWindow;
class Database;
class Downloads;
class FilterLists;
class Library;
class Notifier;
class Permissions;
class Profiles;
class ResourceMonitor;
class Settings;
class Shield;
class Shortcuts;
class SiteRules;
class SuspensionPolicy;
class Workspaces;
class QWebEngineNotification;

// What the command line asks for; also sent to an instance already running.
struct LaunchRequest {
    QStringList urls;
    QString profile, workspace;
    bool newWindow = false, isPrivate = false;

    QByteArray toJson() const;
    static LaunchRequest fromJson(const QByteArray &json);
};

// Builds all parts, connects them and owns the windows.
class App : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString chromiumVersion READ chromiumVersion CONSTANT)
    Q_PROPERTY(QString qtVersion READ qtVersion CONSTANT)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(bool safeGraphics READ safeGraphics CONSTANT)
    Q_PROPERTY(QString securityPatches READ securityPatches CONSTANT)
    Q_PROPERTY(bool http3 READ http3 WRITE setHttp3 NOTIFY launchOptionsChanged)
    Q_PROPERTY(bool hardwareAcceleration READ hardwareAcceleration WRITE setHardwareAcceleration NOTIFY launchOptionsChanged)
    Q_PROPERTY(bool tilingDesktop READ tilingDesktop CONSTANT) // draws no title bars and needs none
    Q_PROPERTY(bool reducedMotion READ reducedMotion CONSTANT)
    Q_PROPERTY(bool tracing READ tracing CONSTANT)
    Q_PROPERTY(QString graphicsApi READ graphicsApi CONSTANT)
public:
    explicit App(bool safeGraphics, QObject *parent = nullptr);
    ~App() override;

    bool start(const LaunchRequest &request);
    void handle(const LaunchRequest &request);

    QString version() const;
    QString chromiumVersion() const;
    QString qtVersion() const;
    QString dataDir() const { return m_dataDir; }
    bool safeGraphics() const { return m_safeGraphics; }
    QString graphicsApi() const;
    static bool tracing() { return qEnvironmentVariableIsSet("AETHER_TRACE"); }

    // Needed before Qt starts, so it lives in a small file of its own.
    static QString launchOptionsPath();
    // Read before the engine starts, so they are not in the database. On unless switched off.
    static bool launchOption(const QString &name);
    void setLaunchOption(const QString &name, bool on);
    bool hardwareAcceleration() const { return launchOption(QStringLiteral("hardwareAcceleration")); }
    void setHardwareAcceleration(bool on) { setLaunchOption(QStringLiteral("hardwareAcceleration"), on); }
    QString securityPatches() const;
    bool http3() const { return launchOption(QStringLiteral("http3")); }
    void setHttp3(bool on) { setLaunchOption(QStringLiteral("http3"), on); }

    Q_INVOKABLE QObject *openWindow(bool isPrivate = false, const QString &profile = {}, const QUrl &url = {},
                                    const QString &workspace = {});
    Q_INVOKABLE void windowClosed(QObject *controller);
    Q_INVOKABLE void copyText(const QString &text) const;
    Q_INVOKABLE QString localPath(const QUrl &url) const { return url.toLocalFile(); }
    // Only for schemes the browser does not handle itself.
    Q_INVOKABLE void openExternally(const QUrl &url) const;
    Q_INVOKABLE QString handlerFor(const QUrl &url) const;
    Q_INVOKABLE bool isDefaultBrowser() const;
    Q_INVOKABLE void makeDefaultBrowser() const;
    // Sessions kept under a name.
    Q_INVOKABLE QVariantList savedSessions() const; // [{name, tabs, created}]
    Q_INVOKABLE void saveSessionAs(const QString &name);
    Q_INVOKABLE bool openSavedSession(const QString &name);
    Q_INVOKABLE void deleteSavedSession(const QString &name);
    // Mozilla's Readability with the code that shows its result.
    Q_INVOKABLE QString readerScript() const;
    Q_INVOKABLE QString loginScript() const;
    Q_INVOKABLE QString pageTool(const QString &name) const; // sites, media or picker
    // A folder or .zip the engine can install, made from a .crx if need be; empty if unusable.
    Q_INVOKABLE QString extensionSource(const QUrl &file) const;
    Q_INVOKABLE QString uniqueId() const { static int n = 0; return QString::number(++n); }
    Q_INVOKABLE QString systemLanguage() const; // such as "en"
    Q_INVOKABLE void quit();
    Q_INVOKABLE void restart();
    Q_INVOKABLE QVariantList dnsProviders() const;
    Q_INVOKABLE bool retryWithSystemDns(const QUrl &url);
    Q_INVOKABLE void pageShown();
    // Prints a page's own timings for scripts/pageload.py when AETHER_TRACE is set.
    Q_INVOKABLE void tracePage(const QUrl &url, const QString &timings) const; // first page painted, for the benchmark
    Q_INVOKABLE void setTheme(bool dark) const;
    // Saves part of a picture as PNG in the download folder; an empty area means all. Returns the path.
    Q_INVOKABLE QString savePicture(const QVariant &image, const QRectF &area, const QString &title) const;
    Q_INVOKABLE void openFile(const QString &path) const; // one this browser has just written
    Q_INVOKABLE void copyPicture(const QVariant &image, const QRectF &area) const;
    bool tilingDesktop() const;
    bool reducedMotion() const;

    // For tests.
    template <typename T> T *part() const { return findChild<T *>(Qt::FindDirectChildrenOnly); }
    QList<QQuickWindow *> windows() const;

Q_SIGNALS:
    void sessionsChanged();
    void message(const QString &text, const QString &kind);
    void launchOptionsChanged();

private:
    struct Window {
        std::unique_ptr<BrowserWindow> controller;
        QPointer<QQuickWindow> window;
    };
    void saveSession();
    int restoreSession();
    QJsonArray sessionData() const;
    int openWindows(const QJsonArray &windows);
    void registerTypes();
    void trace(const char *what) const;

    bool m_safeGraphics;
    QString m_dataDir, m_cacheDir;
    std::unique_ptr<Database> m_db;
    Settings *m_settings;
    Workspaces *m_workspaces;
    SiteRules *m_rules;
    FilterLists *m_lists;
    Shield *m_shield;
    Permissions *m_permissions;
    Downloads *m_downloads;
    Library *m_library;
    AddressResolver *m_address;
    Shortcuts *m_shortcuts;
    ResourceMonitor *m_resources;
    SuspensionPolicy *m_suspension;
    Notifier *m_notifier;
    Profiles *m_profiles;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    std::unique_ptr<QQmlComponent> m_windowComponent;
    std::vector<Window> m_windows;
    class DnsGuard *m_dns;
    class Vault *m_vault;
    class Updates *m_updates;
    class Suggestions *m_suggestions;
    class Assistant *m_assistant;
    class Importer *m_importer;
    class Desktop *m_desktop;
    QTimer m_sessionTimer, m_purgeTimer;
    bool m_quitting = false, m_firstPage = true, m_crashedBefore = false;
};
