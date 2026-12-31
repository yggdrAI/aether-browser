// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window
import QtQuick.Effects
import QtWebEngine
import Aether.Core
import Aether.UI

ApplicationWindow {
    id: win
    required property var browser        // BrowserWindow controller from C++
    readonly property var tabs: browser.tabs
    readonly property bool isPrivate: browser.isPrivate
    readonly property int currentId: tabs.current
    readonly property var space: Workspaces.revision, Workspaces.get(tabs.workspace)
    readonly property string profileName: Workspaces.revision, browser.profileFor(tabs.workspace)
    property var views: ({})             // tabId -> WebTab
    property var currentTab: null
    property bool adopting: false        // the next view belongs to a page's request
    property bool pageFullscreen: false
    property var split: []               // two tab ids shown side by side
    readonly property real splitAt: Math.round(pageArea.width * Prefs.splitRatio)
    property bool assistantOpen: false
    onAssistantOpenChanged: if (assistantOpen) dock = ""
    property string dock: ""             // control, media, add or web:<address>, beside the page
    property string dockShown: ""        // the same, and what is just leaving
    onDockChanged: if (dock) { dockShown = dock; assistantOpen = false; }
    readonly property string searchEngine: isPrivate ? Prefs.privateEngine : ""
    property var trails: ({})            // tabs whose history has to be saved
    property int beforeFullscreen: Window.Windowed

    width: 1360; height: 860
    minimumWidth: 640; minimumHeight: 420
    // A small window belongs to the page: the sidebar goes slim until it is asked for.
    readonly property bool cramped: width < 820
    property bool sidebarWanted: false
    onCrampedChanged: sidebarWanted = false
    readonly property bool onTop: Prefs.tabLayout === "top"
    readonly property bool mirrored: Prefs.sidebarSide === "right"
    visible: true
    title: (currentTab?.title || qsTr("New tab")) + (isPrivate ? qsTr(" (private)") : "") + " – AETHER"
    color: "transparent"
    font.family: Theme.sans
    onClosing: App.windowClosed(browser)

    // ---- accent ---------------------------------------------------------------
    readonly property color ownAccent: isPrivate ? "#a78bfa" : space.accent ?? Prefs.accent
    onOwnAccentChanged: if (active) Theme.workspaceAccent = ownAccent
    onActiveChanged: if (active) Theme.workspaceAccent = ownAccent
    Component.onCompleted: { watchLoad(); Theme.workspaceAccent = ownAccent; if (currentTab?.internal) Qt.callLater(focusPage); }

    // ---- tabs --------------------------------------------------------------------
    function register(id, item) { views[id] = item; if (id === currentId) currentTab = item; }
    function unregister(id) { if (split.includes(id)) split = []; if (currentTab === views[id]) currentTab = null; delete views[id]; delete thumbs[id]; }
    onCurrentIdChanged: { preview?.show(null); if (capture) capture.picture = null; currentTab = views[currentId] ?? null; find.close(); sitePanel?.close(); }

    // ---- previews -----------------------------------------------------------------
    property var thumbs: ({})            // tabId -> picture, for the preview at the pointer
    function keepThumb(id, picture) { thumbs[id] = picture; }
    // Made when they are first needed, which keeps the start short.
    readonly property var preview: previewLoader.item
    readonly property var capture: captureLoader.item
    readonly property var sitePanel: siteLoader.item
    function ready(loader) { loader.active = true; return loader.item; }
    function peek(item) { if (item || preview) ready(previewLoader).show(item && item.tabId !== currentId ? item : null); }

    function openTab(url, background, after) {
        const id = browser.open(url, !background, after ?? 0);
        if (background) tabs.set(id, "state", "active"); // starts loading
        return id;
    }
    function newTab() { openTab(isPrivate || Prefs.homePage === "aether://newtab" ? "aether://newtab" : Address.resolve(Prefs.homePage)); addressBar.edit(); }
    // ---- split view, groups, sessions ----------------------------------------------
    function toggleSplit() {
        if (split.includes(currentId)) { split = []; return; }
        const ids = tabs.idsIn(tabs.workspace), at = ids.indexOf(currentId);
        const other = ids.length > 1 ? ids[at + 1] ?? ids[at - 1] : openTab("aether://newtab", true, currentId);
        splitWith(other);
    }
    function splitWith(other) { if (other && other !== currentId) split = [currentId, other]; }
    function nextPane() { if (split.includes(currentId)) { tabs.setCurrent(split[1 - split.indexOf(currentId)]); focusPage(); } }
    function isFolded(group) { return tabs.foldedGroups.includes(tabs.workspace + "/" + group); }
    function askGroup(id, rename) { groupDialog.tabId = id; groupDialog.rename = rename ?? ""; groupName.text = rename ?? tabs.get(id, "group") ?? ""; groupDialog.open(); groupName.forceActiveFocus(); groupName.selectAll(); }
    // History of a tab is written with the session, but only after it changed.
    // ---- limits -----------------------------------------------------------------------
    readonly property bool limited: Prefs.ramLimit > 0 || Prefs.cpuLimit > 0
    property bool watching: false
    property int busyRounds: 0
    onLimitedChanged: watchLoad()
    function watchLoad() { if (limited === watching) return; watching = limited; if (watching) Resources.watch(5000); else Resources.unwatch(5000); }
    Component.onDestruction: if (watching) Resources.unwatch(5000)
    Connections { target: Resources; enabled: win.limited; function onUpdated() { win.keepLimits(); } }
    property real eased: 0 // when the last tab was put to rest; its memory takes a moment to come back
    function keepLimits() {
        const back = [];
        for (const id in views) { const t = views[id]; if (t?.view && !t.internal && !t.shown && t.state !== "discarded") back.push(t); }
        if (Prefs.ramLimit > 0 && Resources.memory > Prefs.ramLimit * 1048576 && Date.now() - eased > 4000) {
            eased = Date.now();
            back.sort((a, b) => a.lastActive - b.lastActive);
            const next = i => { if (back[i]) back[i].considerSuspension(true, why => { if (why) next(i + 1); }); }; // the first that may sleep
            next(0);
        }
        busyRounds = Prefs.cpuLimit > 0 && Resources.cpu > Prefs.cpuLimit ? busyRounds + 1 : 0;
        if (busyRounds >= 2) {
            const load = t => Resources.forPid(t.view.renderProcessPid).cpu ?? 0;
            back.filter(t => t.state === "active").sort((a, b) => load(b) - load(a)).some(t => t.calm());
            busyRounds = 0;
        }
    }
    // ---- private windows ----------------------------------------------------------------
    function newIdentity() { if (!isPrivate) { App.openWindow(true); return; } App.openWindow(true); Qt.callLater(win.close); }
    Timer { interval: Math.max(1, Prefs.privateMinutes) * 60000; running: win.isPrivate && Prefs.privateMinutes > 0 && !win.active; onTriggered: win.close() }
    readonly property bool moves: Theme.settled && Theme.moving
    readonly property bool veiled: isPrivate && Prefs.privateVeil && Qt.application.state !== Qt.ApplicationActive
    function trailChanged(id) { if (!isPrivate) { trails[id] = true; trailTimer.restart(); } }
    Timer { id: trailTimer; interval: 800; onTriggered: win.keepTrails() }
    function keepTrails() { for (const id in trails) if (views[id]?.view) tabs.set(Number(id), "wholeTrail", views[id].wholeTrail()); trails = {}; }
    function showSetting(file, label) { openPage("settings/" + file.replace("Settings", "").toLowerCase()); Theme.wanted = ""; Qt.callLater(() => Theme.wanted = label); }
    function translate() {
        const url = String(currentTab?.url ?? "");
        if (!/^https?:/.test(url)) return;
        if (!Prefs.translateAgreed) { translateDialog.open(); return; }
        const m = url.match(/^(https?):\/\/([^/:?#]+)(?::\d+)?([^#]*)/), to = Prefs.translateTo || App.systemLanguage();
        const name = m[2].replace(/-/g, "--").replace(/\./g, "-");
        openTab(`https://${name}.translate.goog${m[3] || "/"}${m[3].includes("?") ? "&" : "?"}_x_tr_sl=auto&_x_tr_tl=${to}&_x_tr_hl=${to}`, false, currentId);
    }
    function showLogins(anchor) {
        const tab = currentTab;
        popUp(anchor, anchor.width - 248, anchor.height + 6, tab.logins.map(l => ({ text: l.user || qsTr("Saved password"), icon: "key-round", run: () => tab.fillLogin(l.user) })).concat([null, { text: qsTr("Manage passwords"), icon: "settings", run: () => openPage("settings/passwords") }]));
    }
    // Icons and state of the commands, for buttons the user can arrange.
    readonly property var icons: ({ newTab: "plus", closeTab: "x", reopenTab: "undo-2", duplicateTab: "copy", newWindow: "square", privateWindow: "venetian-mask", fullscreen: "maximize", toggleSidebar: "panel-left", tabLayout: "panel-top",
        nextTab: "arrow-right", previousTab: "arrow-left", nextWorkspace: "layers", previousWorkspace: "layers", quit: "log-in", address: "globe", back: "arrow-left", forward: "arrow-right", reload: "rotate-cw", hardReload: "refresh-cw", home: "house", find: "search",
        zoomIn: "zoom-in", zoomOut: "zoom-out", zoomReset: "search", savePdf: "printer", bookmark: "bookmark", devTools: "code-xml", history: "history", bookmarks: "library", downloads: "download", shield: "shield", performance: "gauge", settings: "settings",
        palette: "command", split: "columns-2", nextPane: "square-split-horizontal", groupTab: "folder-plus", reader: "book-open-text", translate: "languages", assistant: "sparkles", media: "music", control: "cpu", pickElement: "eraser", newIdentity: "venetian-mask", sessions: "square-stack", readLater: "book-open", extensions: "puzzle", searchTabs: "layers", captureArea: "camera", capturePage: "image", lastTab: "arrow-right" })
    function labelOf(action) { return Shortcuts.list().find(c => c.action === action)?.label ?? action; }
    // Look up the configured action once. A computed optional call in a
    // delegate can silently skip the command on Qt Quick.
    function runButton(action) {
        const run = commands[action];
        if (!Object.prototype.hasOwnProperty.call(commands, action) || typeof run !== "function") {
            toast(qsTr("Choose another button in Layout settings"), "info");
            return;
        }
        if (!currentTab?.view) {
            if (action === "readLater") return openPage("reading");
            if (action === "bookmark") return openPage("bookmarks");
            if (["reader", "find", "zoomIn", "zoomOut", "zoomReset", "reload", "hardReload", "savePdf", "capturePage", "translate", "devTools"].includes(action))
                return toast(qsTr("Open a web page first"), "info");
        }
        if (action === "devTools" && !Prefs.developerTools)
            return toast(qsTr("Enable developer tools in Settings first"), "info");
        if ((action === "back" && !currentTab?.canGoBack) || (action === "forward" && !currentTab?.canGoForward))
            return toast(qsTr("No more pages in this direction"), "info");
        run();
    }
    function isOn(action) { return action === "reader" ? !!currentTab?.reading : action === "split" ? split.includes(currentId) : action === "assistant" ? assistantOpen : action === "media" || action === "control" ? dock === action : action === "readLater" ? (Library.readingRevision, !!currentTab && !currentTab.internal && Library.isInReading(currentTab.url)) : action === "extensions" ? currentTab?.pagePart === "extensions" : action === "settings" ? currentTab?.pageName === "settings" && currentTab.pagePart !== "extensions" : currentTab?.pageName === action; }

    // Through the view, which may still wait for an answer.
    function calmly(id, act) { if (views[id]) views[id].whenQuiet(act); else act(); }
    function closeTab(id) { calmly(id, () => tabs.close(id)); }
    function closeAll(ids) { ids.forEach(closeTab); }
    function go(url) {
        if (String(url).startsWith("aether:")) return openPage(String(url).replace(/^aether:\/*/, ""));
        if (!/^(https?|file|about|data|view-source|blob):/.test(String(url))) return askExternal(url, "");
        if (currentTab) currentTab.navigate(url); else openTab(url);
    }
    // Internal pages open once per workspace, or in place of an empty tab.
    function openPage(name) {
        const url = "aether://" + name, base = name.replace(/[/?#].*$/, "");
        for (const id of tabs.idsIn(tabs.workspace))
            if (base !== "newtab" && views[id]?.pageName === base) { tabs.set(id, "url", url); tabs.setCurrent(id); return; }
        if (currentTab?.pageName === "newtab") tabs.set(currentId, "url", url);
        else openTab(url);
    }
    function reload(hard) { currentTab?.reload(hard); }
    function stop() { currentTab?.view?.stop(); }
    function goHome() { const h = Address.resolve(Prefs.homePage); if (String(h).startsWith("aether:")) openPage("newtab"); else go(h); }
    function focusPage() { (currentTab?.view ?? pageArea).forceActiveFocus(); }
    // A page opened a window: it continues in a tab next to its opener.
    function adopt(request, opener) {
        const background = request.destination === WebEngineNewWindowRequest.InNewBackgroundTab;
        adopting = true;
        const id = tabs.add(String(request.requestedUrl) || "about:blank", opener.profile, !background, opener.tabId, opener.workspace);
        tabs.set(id, "state", "active");
        const view = views[id]?.view;
        adopting = false;
        if (view) request.openIn(view);
    }
    function toggleBookmark() {
        if (!currentTab || currentTab.internal) return;
        if (Library.isBookmarked(currentTab.url, tabs.workspace)) Library.removeBookmark(currentTab.url, tabs.workspace);
        else { Library.addBookmark(currentTab.url, currentTab.title, tabs.workspace); toast(qsTr("Bookmarked in %1").arg(space.name), "good"); }
    }
    function goToSpace(id) {
        tabs.workspace = id;
        if (!tabs.current) openTab("aether://newtab");
    }
    function stepSpace(d) {
        if (isPrivate) return;
        let i = 0;
        while (Workspaces.idAt(i) !== tabs.workspace && i < Workspaces.count) ++i;
        goToSpace(Workspaces.idAt((i + d + Workspaces.count) % Workspaces.count));
    }
    function setPageFullscreen(on) {
        if (on === pageFullscreen) return;
        if (on) { beforeFullscreen = visibility; pageFullscreen = true; showFullScreen(); toast(qsTr("Press Esc to leave full screen"), "info"); }
        else { pageFullscreen = false; visibility = beforeFullscreen; }
    }
    function toggleFullscreen() {
        if (pageFullscreen) { currentTab?.view?.triggerWebAction(WebEngineView.ExitFullScreen); setPageFullscreen(false); }
        else if (visibility === Window.FullScreen) visibility = beforeFullscreen;
        else { beforeFullscreen = visibility; showFullScreen(); }
    }
    function sleepTab(id) {
        views[id]?.considerSuspension(true, why => { if (why) toast(qsTr("This tab stays awake: %1").arg(why), "info"); });
    }
    function wakeTab(id) { tabs.set(id, "state", "active"); if (views[id]?.view) views[id].view.lifecycleState = WebEngineView.LifecycleState.Active; }
    function readLater() {
        if (!currentTab || currentTab.internal) return;
        if (Library.isInReading(currentTab.url)) { Library.removeReading(currentTab.url); toast(qsTr("Taken off the reading list"), "info"); }
        else { Library.addReading(currentTab.url, currentTab.title); toast(qsTr("Kept for later"), "good", qsTr("Show"), () => openPage("reading")); }
    }
    function sleepOthers() { for (const id in views) if (Number(id) !== currentId) views[id].considerSuspension(true); }
    function openDevTools() {
        if (!Prefs.developerTools || !currentTab?.view) return;
        devTools.createObject(null, { target: currentTab.view });
    }
    function savePdf(tab = currentTab) {
        if (!tab?.view) return;
        const name = (tab.title || "page").replace(/[/\\:*?"<>|\x00-\x1f]/g, " ").trim().slice(0, 80);
        tab.view.printToPdf(Prefs.downloadDir + "/" + name + "-" + Qt.formatDateTime(new Date(), "yyyyMMdd-HHmmss") + ".pdf");
    }
    function toast(text, kind, action, run) { toasts.show(text, kind, action, run); }
    function showZoom(f) { toast(qsTr("Zoom %1 %").arg(Math.round(f * 100)), "info"); }
    function toggleSitePanel() { if (sitePanel?.opened) sitePanel.close(); else if (currentTab && !currentTab.internal) ready(siteLoader).open(); }
    function permissionIcon(kind) {
        return ({ Camera: "camera", Microphone: "mic", Location: "map-pin", Notifications: "bell", Screen: "monitor", Clipboard: "clipboard", Fonts: "type", Pointer: "mouse-pointer" })[kind] ?? "info";
    }

    Connections {
        target: win.tabs
        // Closing the last tab of a workspace leaves an empty one, in a private
        // window it closes the window.
        function onWorkspaceEmptied(workspace) {
            if (win.isPrivate) Qt.callLater(win.close);
            else if (workspace === win.tabs.workspace) Qt.callLater(() => { if (!win.tabs.current) win.openTab("aether://newtab"); });
        }
    }
    Connections {
        target: Workspaces
        function onRemoved(id) { win.tabs.closeWorkspace(id); if (win.tabs.workspace === id) win.goToSpace(Workspaces.idAt(0)); }
    }
    Connections { target: App; function onMessage(text, kind) { win.toast(text, kind); } }
    Connections {
        target: Downloads
        enabled: win.active
        function onStarted(name) { win.toast(qsTr("Downloading %1").arg(name), "info", qsTr("Show"), () => win.openPage("downloads")); }
        function onFinished(id, name, state) {
            if (state === "unconfirmed") win.toast(qsTr("%1 may be unsafe and needs your decision").arg(name), "warning", qsTr("Review"), () => win.openPage("downloads"));
            else if (state === "done") win.toast(qsTr("Downloaded %1").arg(name), "good", qsTr("Show"), () => Downloads.showInFolder(id));
            else if (state === "failed") win.toast(qsTr("%1 could not be downloaded").arg(name), "warning");
        }
    }
    Timer { interval: 20000; repeat: true; running: true; onTriggered: { for (const id in win.views) if (Number(id) !== win.currentId) win.views[id].considerSuspension(false); } }

    // ---- shortcuts -------------------------------------------------------------------
    readonly property var commands: ({
        newTab: () => newTab(), closeTab: () => closeTab(currentId), reopenTab: () => { if (!tabs.reopenClosed()) toast(qsTr("There is no closed tab to reopen"), "info"); },
        duplicateTab: () => tabs.duplicate(currentId), nextTab: () => tabs.step(1), previousTab: () => tabs.step(-1), lastTab: () => tabs.activateAt(-1),
        newWindow: () => App.openWindow(), privateWindow: () => App.openWindow(true), fullscreen: () => toggleFullscreen(),
        palette: () => { palette.active = true; palette.item.show(); }, searchTabs: () => { palette.active = true; palette.item.show("", true); }, readLater: () => readLater(), captureArea: () => ready(captureLoader).area_(), capturePage: () => ready(captureLoader).whole(), extensions: () => openPage("settings/extensions"), split: () => toggleSplit(), nextPane: () => nextPane(), groupTab: () => askGroup(currentId), tabLayout: () => Prefs.set("tabLayout", Prefs.tabLayout === "top" ? "side" : "top"),
        reader: () => currentTab?.toggleReader(), translate: () => translate(), assistant: () => assistantOpen = !assistantOpen, media: () => dock = dock === "media" ? "" : "media", control: () => dock = dock === "control" ? "" : "control",
        pickElement: () => { if (currentTab?.view) currentTab.pick(); else toast(qsTr("Open a web page first"), "info"); }, newIdentity: () => newIdentity(), sessions: () => openPage("settings/sessions"),
        toggleSidebar: () => { if (cramped && Prefs.tabLayout !== "top") sidebarWanted = !sidebarWanted; else Prefs.set("sidebarCollapsed", !Prefs.sidebarCollapsed); }, nextWorkspace: () => stepSpace(1), previousWorkspace: () => stepSpace(-1), quit: () => App.quit(),
        address: () => addressBar.edit(), back: () => currentTab?.goBack(), forward: () => currentTab?.goForward(), reload: () => reload(false), hardReload: () => reload(true), home: () => goHome(),
        find: () => find.open(), zoomIn: () => currentTab?.setZoom((currentTab.view?.zoomFactor ?? 1) + 0.1), zoomOut: () => currentTab?.setZoom((currentTab.view?.zoomFactor ?? 1) - 0.1), zoomReset: () => currentTab?.setZoom(Prefs.defaultZoom),
        savePdf: () => savePdf(), bookmark: () => toggleBookmark(), devTools: () => openDevTools(), history: () => openPage("history"), bookmarks: () => openPage("bookmarks"), downloads: () => openPage("downloads"),
        shield: () => openPage("shield"), performance: () => openPage("performance"), settings: () => openPage("settings")
    })
    property bool recordingKeys: false // the settings page listens instead
    Instantiator {
        model: Shortcuts
        Shortcut {
            required property string action
            required property string keys
            sequence: keys
            enabled: keys !== "" && !win.recordingKeys
            onActivated: win.commands[action]()
        }
    }
    Instantiator { model: 8; Shortcut { required property int index; sequence: "Ctrl+" + (index + 1); onActivated: win.tabs.activateAt(index) } }
    Shortcut { sequence: "F5"; enabled: !win.recordingKeys; onActivated: win.reload(false) }
    Shortcut { sequence: "Ctrl++"; enabled: !win.recordingKeys; onActivated: win.commands.zoomIn() }
    Shortcut { sequence: "Escape"; enabled: win.pageFullscreen || find.visible || (win.currentTab?.loading ?? false); onActivated: win.pageFullscreen ? win.toggleFullscreen() : find.visible ? find.close() : win.stop() }

    // ---- look -----------------------------------------------------------------------------
    // Where the desktop draws no title bar, or one that would not match, AETHER brings its own controls.
    readonly property bool ownFrame: Prefs.windowControls === "show" || Prefs.windowControls === "auto" && !App.tilingDesktop && Qt.platform.os !== "osx"
    flags: ownFrame ? Qt.Window | Qt.FramelessWindowHint : Qt.Window
    readonly property bool rounded: ownFrame && visibility === Window.Windowed
    function toggleMaximized() { if (visibility === Window.Maximized) showNormal(); else showMaximized(); }
    // What menus and panels of glass look through.
    readonly property var frosting: frost
    // The picture is held only while glass is open. It lets go before the window
    // does: an effect that still looks at a window while it goes away crashes.
    property int glassOpen: 0
    function openGlass() { ++glassOpen; if (glassOpen === 1) frost.sourceItem = win.contentItem; frost.scheduleUpdate(); }
    function dropGlass() { glassOpen = -1000; frost.sourceItem = null; } // called by App before the window is deleted
    function closeGlass() { if (glassOpen > 0 && --glassOpen === 0) frost.sourceItem = null; }
    Frosting { id: frost; live: false }
    background: Backdrop { radius: win.rounded ? 14 : 0 }
    readonly property bool bare: pageFullscreen
    // Made when first needed, so they do not slow down the start.
    Loader { id: strip; visible: !win.bare && win.onTop; active: visible || item !== null; width: parent.width; sourceComponent: TabStrip { win: win; keep: win.ownFrame ? 110 : 0 } }
    readonly property int stripHeight: strip.visible ? strip.height : 0
    // The bar of icons, or the sidebar with the tabs.
    readonly property var side: sideBox.item
    Loader {
        id: sideBox
        visible: !win.bare
        x: win.mirrored ? parent.width - width : 0; y: win.onTop ? marks.y + marks.height : 0
        width: item?.width ?? 0; height: parent.height - y
        sourceComponent: win.onTop ? rail : bar
        Component { id: bar; Sidebar { win: win; height: sideBox.height } }
        Component { id: rail; Rail { win: win; height: sideBox.height } }
    }

    Item {
        id: toolbar
        visible: !win.bare
        x: win.onTop || win.mirrored ? 0 : sideBox.width
        width: parent.width - (win.onTop ? 0 : sideBox.width)
        y: win.stripHeight; height: Theme.bar + (win.onTop ? 0 : 6)
        readonly property bool tight: width < 760
        // Only unused toolbar space should move or maximize the window.
        Item {
            anchors.fill: parent
            DragHandler { target: null; onActiveChanged: if (active) win.startSystemMove() }
            TapHandler { onDoubleTapped: win.toggleMaximized() }
        }
        Row {
            id: left
            x: win.onTop || win.mirrored ? 8 : 4; anchors.verticalCenter: parent.verticalCenter; spacing: 6
            IconButton { visible: !win.onTop && (win.side?.compact ?? false); anchors.verticalCenter: parent.verticalCenter; width: 34; height: 34; iconName: "panel-left"; tip: qsTr("Sidebar"); onClicked: win.commands.toggleSidebar() }
            AGlass {
                width: ways.width + 6; height: 38; radius: Theme.radius + 1; flat: true
                Row {
                    id: ways
                    x: 3; y: 3
                    IconButton { iconName: "arrow-left"; tip: qsTr("Back"); enabled: win.currentTab?.canGoBack ?? false; onClicked: win.commands.back() }
                    IconButton { iconName: "arrow-right"; tip: qsTr("Forward"); enabled: win.currentTab?.canGoForward ?? false; onClicked: win.commands.forward() }
                    IconButton {
                        readonly property bool busy: win.currentTab?.loading ?? false
                        iconName: busy ? "x" : "rotate-cw"; tip: busy ? qsTr("Stop") : qsTr("Reload"); enabled: !!win.currentTab && !win.currentTab.internal
                        onClicked: busy ? win.stop() : win.reload(false)
                    }
                }
            }
        }
        AddressBar {
            id: addressBar
            win: win
            anchors.verticalCenter: parent.verticalCenter
            readonly property real room: parent.width - left.x - left.width - right.width - (star.visible ? 72 : 34)
            width: Prefs.addressWidth === "wide" ? room : Math.min(780, room)
            x: Math.max(left.x + left.width + (star.visible ? 48 : 10), Math.min((parent.width - width) / 2, parent.width - right.width - width - 20))
        }
        IconButton { // left of the address, where the eye looks for it
            id: star
            readonly property bool saved: Library.bookmarksRevision, enabled && Library.isBookmarked(win.currentTab.url, win.tabs.workspace)
            visible: win.onTop; enabled: !!win.currentTab && !win.currentTab.internal
            anchors { right: addressBar.left; rightMargin: 4; verticalCenter: parent.verticalCenter } width: 34; height: 34
            iconName: saved ? "bookmark-check" : "bookmark"; active: saved; tip: saved ? qsTr("Remove the bookmark") : qsTr("Bookmark this page") + "  " + Shortcuts.sequence("bookmark"); onClicked: win.toggleBookmark()
        }
        Row {
            id: right
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } spacing: 2
            Repeater {
                model: toolbar.tight ? [] : Prefs.toolbarItems
                IconButton {
                    required property string modelData
                    width: 34; height: 34
                    iconName: win.icons[modelData] ?? "command"
                    tip: !win.currentTab?.view && modelData === "readLater" ? qsTr("Reading list") : win.labelOf(modelData) + (Shortcuts.sequence(modelData) ? "  " + Shortcuts.sequence(modelData) : "")
                    active: win.isOn(modelData)
                    onClicked: win.runButton(modelData)
                }
            }
            IconButton { // only while something is on its way
                visible: Downloads.active > 0
                width: 34; height: 34; iconName: "download"; active: true; tip: qsTr("%1 downloads running").arg(Downloads.active); onClicked: win.openPage("downloads")
                Rectangle { height: 2; radius: 1; color: Theme.accent; x: 7; y: parent.height - 5; width: (parent.width - 14) * Math.max(0.08, Downloads.progress) }
            }
            IconButton { visible: win.onTop; width: 34; height: 34; iconName: "panel-left"; iconColor: Prefs.sidebarCollapsed ? Theme.textFaint : Theme.textMuted; tip: Prefs.sidebarCollapsed ? qsTr("Show the sidebar") : qsTr("Hide the sidebar"); onClicked: win.commands.toggleSidebar() }
            IconButton { visible: win.currentTab?.audible ?? false; width: 34; height: 34; iconName: "music"; active: win.dock === "media"; tip: qsTr("Media controls") + "  " + Shortcuts.sequence("media"); onClicked: win.commands.media() }
            IconButton { id: menuButton; width: 34; height: 34; iconName: "menu"; tip: qsTr("Menu"); onClicked: win.showMainMenu(menuButton) }
            Item { visible: controls.active; width: 6; height: 1 }
            Loader { id: controls; active: win.ownFrame && win.stripHeight === 0; visible: active; anchors.verticalCenter: parent.verticalCenter; sourceComponent: WindowControls { win: win } }
        }
    }
    Loader {
        id: marks
        visible: !win.bare && (Prefs.bookmarksBar === "always" || Prefs.bookmarksBar === "newtab" && win.currentTab?.pageName === "newtab" && Library.bookmarksRevision >= 0 && Library.bookmarks(win.tabs.workspace).length > 0)
        active: visible
        x: toolbar.x; y: toolbar.y + toolbar.height; width: toolbar.width; height: active ? 34 : 0
        sourceComponent: BookmarksBar { win: win }
    }
    Loader { active: win.ownFrame && win.stripHeight > 0 && !win.bare; anchors { right: parent.right; rightMargin: 10 } y: 8; sourceComponent: WindowControls { win: win } }
    Loader { active: win.rounded; anchors.fill: parent; z: 90; sourceComponent: FrameEdges { win: win } }

    // ---- pages ----------------------------------------------------------------------------------
    RectangularShadow { visible: !win.bare; anchors.fill: pageArea; radius: Theme.radiusSheet; blur: 30; offset.y: 6; color: Qt.alpha("#000000", Theme.dark ? 0.42 : 0.16) }
    Room { id: sideRoom; wish: win.side?.wanted ?? 0; direct: win.side?.resizing ?? false }
    Room { id: dockRoom; wish: win.assistantOpen ? assistant.width + 8 : win.dock !== "" ? dockBox.width + 8 : 0 }
    component Drawer: Loader { // comes in from the edge beside the page
        id: drawer
        property bool open: false
        visible: open || opacity > 0; active: visible || item !== null
        opacity: open ? 1 : 0; Behavior on opacity { NumberAnimation { duration: drawer.open ? Theme.normal : Theme.fast } }
        transform: Translate { x: drawer.open ? 0 : 36 * Theme.travel; Behavior on x { NumberAnimation { duration: drawer.open ? Theme.slow : Theme.normal; easing.type: drawer.open ? Theme.pop : Easing.OutCubic; easing.overshoot: 1 } } }
    }
    Item {
        id: pageArea
        anchors { fill: parent; leftMargin: win.bare ? 0 : win.mirrored ? 8 : sideRoom.size; topMargin: win.bare ? 0 : marks.y + marks.height; rightMargin: win.bare ? 0 : (win.mirrored ? sideRoom.size : 8) + dockRoom.size; bottomMargin: win.bare ? 0 : 8 }
        focus: true
        Rectangle { anchors.fill: parent; visible: !Theme.glassy; color: Theme.page }
        Repeater {
            model: win.tabs
            WebTab { win: win }
        }
        Item { // between the halves of a split view
            id: divider
            visible: win.split.includes(win.currentId)
            x: win.splitAt - 4; width: 8; height: parent.height; z: 3
            Rectangle { anchors.fill: parent; color: Theme.base }
            Rectangle { anchors.centerIn: parent; width: 3; height: 36; radius: 2; color: grip.active || over.hovered ? Theme.accent : Theme.lineStrong }
            HoverHandler { id: over; cursorShape: Qt.SplitHCursor }
            DragHandler { id: grip; target: null; onCentroidChanged: if (active) Prefs.set("splitRatio", Math.max(0.2, Math.min(0.8, divider.mapToItem(pageArea, centroid.position.x, 0).x / pageArea.width))) }
            TapHandler { onDoubleTapped: Prefs.set("splitRatio", 0.5) }
        }
        Rectangle { // which half has the keyboard
            visible: divider.visible; z: 3; height: 2; color: Theme.accent
            x: win.currentTab?.x ?? 0; width: win.currentTab?.width ?? 0
        }
    }
    Drawer {
        id: assistant
        open: win.assistantOpen && !win.bare; width: Math.min(360, win.width * 0.4)
        anchors { left: pageArea.right; leftMargin: 8; top: pageArea.top; bottom: pageArea.bottom }
        sourceComponent: AssistantPanel { win: win }
    }
    Drawer {
        id: dockBox
        open: win.dock !== "" && !win.bare; width: Math.min(win.dockShown.startsWith("web:") ? 420 : 340, win.width * 0.45)
        anchors { left: pageArea.right; leftMargin: 8; top: pageArea.top; bottom: pageArea.bottom }
        sourceComponent: Dock { win: win }
    }
    // Our own glass pages are round themselves.
    PageCorners { visible: !win.bare && !(Theme.glassy && win.currentTab?.internal && !divider.visible); anchors.fill: pageArea; radius: Theme.radiusSheet; color: Theme.chrome }
    Rectangle { visible: !win.bare; anchors.fill: pageArea; radius: Theme.radiusSheet; color: "transparent"; border.color: Theme.lineStrong }
    Rectangle { // nobody reads along while another program is in front
        id: veil
        readonly property bool on: win.veiled
        onOnChanged: if (on) { lift.stop(); opacity = 1; } else lift.start() // there at once, gone gently
        NumberAnimation { id: lift; target: veil; property: "opacity"; to: 0; duration: Theme.normal }
        opacity: 0; visible: opacity > 0; anchors.fill: pageArea; z: 60; radius: Theme.radiusSheet; color: Theme.base
        Column { anchors.centerIn: parent; spacing: 12
            AIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "venetian-mask"; size: 40; color: Theme.accentText }
            AText { text: qsTr("Hidden while you are away"); color: Theme.textMuted } }
    }
    Loader { id: captureLoader; active: false; anchors.fill: pageArea; z: 40; sourceComponent: Capture { win: win } }
    Loader { id: previewLoader; active: false; anchors.fill: parent; z: 50; sourceComponent: Item { function show(row) { card.show(row); } TabPreview { id: card; win: win } } }

    FindBar { id: find; win: win; anchors { top: pageArea.top; right: pageArea.right; margins: 12 } }
    Rectangle { // address of the link under the pointer
        readonly property string now: win.currentTab?.hoveredLink ?? ""
        property string link
        onNowChanged: if (now) link = now // the last one stays readable while it fades
        opacity: now ? 1 : 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.fast } }
        anchors { left: pageArea.left; bottom: pageArea.bottom; margins: 10 }
        width: Math.min(linkText.implicitWidth + 20, pageArea.width * 0.6); height: 26; radius: Theme.radiusSmall
        color: Theme.raised; border.color: Theme.lineStrong
        AText { id: linkText; anchors { fill: parent; leftMargin: 10; rightMargin: 10 } text: parent.link; font.pixelSize: Theme.small; color: Theme.textMuted; elide: Text.ElideMiddle }
    }
    Loader { id: palette; active: false; sourceComponent: Palette { win: win } }
    Toasts { id: toasts; width: pageArea.width; anchors { bottom: pageArea.bottom; bottomMargin: 22; horizontalCenter: pageArea.horizontalCenter } }

    Loader { id: siteLoader; active: false; sourceComponent: SitePanel { win: win; parent: pageArea; x: Math.max(8, Math.min(pageArea.width - width - 8, toolbar.x + addressBar.x + addressBar.width - width - pageArea.x)); y: 4 } }

    // ---- menus --------------------------------------------------------------------------------------
    AMenu { id: menu }
    function popUp(item, x, y, list) { menu.parent = item; menu.show(list.filter(e => !e?.id || !Prefs.hiddenMenuItems.includes(e.id)), x, y); }
    // Entries of the page menu that can be hidden in the settings.
    readonly property var menuChoices: [{ id: "private", label: qsTr("Open link in private window"), icon: "venetian-mask" }, { id: "split", label: qsTr("Open link in split view"), icon: "columns-2" }, { id: "saveLink", label: qsTr("Save link"), icon: "download" }, { id: "search", label: qsTr("Search for the selection"), icon: "search" },
        { id: "assistant", label: qsTr("Ask the assistant"), icon: "sparkles" }, { id: "reader", label: qsTr("Reader view"), icon: "book-open-text" }, { id: "translate", label: qsTr("Translate"), icon: "languages" }, { id: "pdf", label: qsTr("Save as PDF"), icon: "printer" }, { id: "source", label: qsTr("View source"), icon: "file-code" }, { id: "block", label: qsTr("Block here"), icon: "ban" }, { id: "inspect", label: qsTr("Inspect"), icon: "code-xml" }]
    function keysOf(action) { return Shortcuts.sequence(action); }
    function showMainMenu(anchor) {
        const web = !!currentTab?.view;
        popUp(anchor, anchor.width - 268, anchor.height + 8, [
            { text: qsTr("New tab"), icon: "plus", keys: keysOf("newTab"), run: commands.newTab },
            { text: qsTr("New window"), icon: "square", keys: keysOf("newWindow"), run: commands.newWindow },
            { text: qsTr("New private window"), icon: "venetian-mask", keys: keysOf("privateWindow"), run: commands.privateWindow },
            { text: qsTr("Reopen closed tab"), icon: "undo-2", keys: keysOf("reopenTab"), enabled: tabs.closedCount > 0, run: commands.reopenTab }, null,
            { text: qsTr("Command palette"), icon: "command", keys: keysOf("palette"), run: commands.palette },
            { text: qsTr("Reader view"), icon: "book-open-text", keys: keysOf("reader"), enabled: web, checked: !!currentTab?.reading, run: commands.reader },
            { text: qsTr("Translate"), icon: "languages", enabled: web, run: commands.translate },
            { text: qsTr("Media controls"), icon: "music", keys: keysOf("media"), enabled: web, checked: dock === "media", run: commands.media },
            { text: qsTr("Control and web apps"), icon: "cpu", keys: keysOf("control"), checked: dock !== "" && dock !== "media", run: commands.control },
            { text: qsTr("Remove something from the page"), icon: "eraser", keys: keysOf("pickElement"), enabled: web, run: commands.pickElement },
            { text: qsTr("Split view"), icon: "columns-2", keys: keysOf("split"), checked: split.includes(currentId), run: commands.split }, null,
            { text: qsTr("Find in page"), icon: "search", keys: keysOf("find"), enabled: web, run: commands.find },
            { text: qsTr("Zoom in"), icon: "zoom-in", keys: keysOf("zoomIn"), enabled: web, run: commands.zoomIn },
            { text: qsTr("Zoom out"), icon: "zoom-out", keys: keysOf("zoomOut"), enabled: web, run: commands.zoomOut },
            { text: qsTr("Save as PDF"), icon: "printer", keys: keysOf("savePdf"), enabled: web, run: commands.savePdf },
            { text: qsTr("Picture of an area"), icon: "camera", keys: keysOf("captureArea"), run: commands.captureArea },
            { text: qsTr("Picture of the whole page"), icon: "image", keys: keysOf("capturePage"), enabled: web, run: commands.capturePage },
            { text: qsTr("Full screen"), icon: "maximize", keys: keysOf("fullscreen"), run: commands.fullscreen },
            Prefs.developerTools ? { text: qsTr("Developer tools"), icon: "code-xml", keys: keysOf("devTools"), enabled: web, run: commands.devTools } : undefined, null,
            { text: qsTr("Downloads"), icon: "download", keys: keysOf("downloads"), run: commands.downloads },
            { text: qsTr("Settings"), icon: "settings", keys: keysOf("settings"), run: commands.settings },
            { text: qsTr("Quit"), icon: "x", keys: keysOf("quit"), run: commands.quit }]);
    }
    function showSpaceMenu(anchor) {
        const list = [];
        for (let i = 0; i < Workspaces.count; ++i) {
            const w = Workspaces.get(Workspaces.idAt(i));
            list.push({ text: w.name, icon: w.icon, checked: w.id === tabs.workspace, run: () => goToSpace(w.id) });
        }
        popUp(anchor, 0, anchor.height + 4, list.concat([null, { text: qsTr("Manage workspaces"), icon: "sliders-horizontal", run: () => openPage("settings/workspaces") }]));
    }
    function showGroupMenu(anchor, name, at) {
        popUp(anchor, at.x, at.y, [
            { text: isFolded(name) ? qsTr("Unfold") : qsTr("Fold"), icon: "chevron-down", run: () => tabs.foldGroup(name, !isFolded(name)) },
            { text: qsTr("Rename"), icon: "pencil", run: () => askGroup(0, name) },
            { text: qsTr("Dissolve the group"), icon: "list-restart", run: () => { for (const id of tabs.idsIn(tabs.workspace)) if (tabs.get(id, "group") === name) tabs.setGroup(id, ""); } }, null,
            { text: qsTr("Close the group"), icon: "trash-2", run: () => closeAll(tabs.idsIn(tabs.workspace).filter(id => tabs.get(id, "group") === name)) }]);
    }
    function showTabMenu(row, at) {
        const id = row.tabId, list = [
            { text: qsTr("Duplicate"), icon: "copy", run: () => tabs.duplicate(id) },
            { text: row.pinned ? qsTr("Unpin") : qsTr("Pin"), icon: row.pinned ? "pin-off" : "pin", run: () => tabs.set(id, "pinned", !row.pinned) },
            { text: row.muted ? qsTr("Unmute") : qsTr("Mute"), icon: row.muted ? "volume-2" : "volume-x", enabled: !row.internal, run: () => tabs.set(id, "muted", !row.muted) },
            { text: qsTr("Keep awake"), icon: "coffee", checked: row.protectedTab, enabled: !row.internal, run: () => tabs.set(id, "protectedTab", !row.protectedTab) },
            { text: qsTr("Put to sleep"), icon: "moon", enabled: !row.internal && !row.current && !row.asleep, run: () => sleepTab(id) }];
        if (!row.current) list.push({ text: qsTr("Show beside the current tab"), icon: "columns-2", run: () => splitWith(id) });
        list.push(null, { text: qsTr("New group"), icon: "folder-plus", run: () => { tabs.setGroup(id, ""); askGroup(id); } });
        for (const g of tabs.groups()) if (g !== row.group) list.push({ text: qsTr("Add to %1").arg(g), icon: "folder", run: () => tabs.setGroup(id, g) });
        if (row.group) list.push({ text: qsTr("Take out of %1").arg(row.group), icon: "x", run: () => tabs.setGroup(id, "") });
        if (!isPrivate) {
            list.push(null);
            for (let i = 0; i < Workspaces.count; ++i) {
                const w = Workspaces.get(Workspaces.idAt(i));
                if (w.id !== tabs.workspace) list.push({ text: qsTr("Move to %1").arg(w.name), icon: w.icon, run: () => calmly(id, () => tabs.moveToWorkspace(id, w.id, browser.profileFor(w.id))) });
            }
        }
        popUp(row, at.x, at.y, list.concat([null,
            { text: qsTr("Close"), icon: "x", keys: keysOf("closeTab"), run: () => closeTab(id) },
            { text: qsTr("Close the others"), icon: "trash-2", enabled: tabs.countIn(tabs.workspace) > 1, run: () => { tabs.setCurrent(id); closeAll(tabs.idsIn(tabs.workspace).filter(other => other !== id && !tabs.get(other, "pinned"))); } }]));
    }
    function showPageMenu(tab, r) {
        const v = tab.view, link = String(r.linkUrl), media = String(r.mediaUrl), sel = r.selectedText.trim(), E = ContextMenuRequest;
        const image = r.mediaType === E.MediaTypeImage, playable = r.mediaType === E.MediaTypeVideo || r.mediaType === E.MediaTypeAudio;
        const act = a => () => v.triggerWebAction(a);
        const list = [];
        if (link) list.push({ text: qsTr("Open link in new tab"), icon: "plus", run: () => openTab(link, true, tab.tabId) },
            { id: "split", text: qsTr("Open link in split view"), icon: "columns-2", run: () => splitWith(openTab(link, true, tab.tabId)) },
            isPrivate ? undefined : { id: "private", text: qsTr("Open link in private window"), icon: "venetian-mask", run: () => App.openWindow(true, "", link) },
            { text: qsTr("Copy link"), icon: "link", run: act(WebEngineView.CopyLinkToClipboard) }, { id: "saveLink", text: qsTr("Save link"), icon: "download", run: act(WebEngineView.DownloadLinkToDisk) }, null);
        if (image) list.push({ text: qsTr("Open image in new tab"), icon: "image", enabled: /^(https?|data):/.test(media), run: () => openTab(media, true, tab.tabId) },
            { text: qsTr("Copy image"), icon: "copy", run: act(WebEngineView.CopyImageToClipboard) }, { text: qsTr("Save image"), icon: "download", run: act(WebEngineView.DownloadImageToDisk) }, null);
        if (playable) list.push({ text: qsTr("Play or pause"), icon: "play", run: act(WebEngineView.ToggleMediaPlayPause) }, { text: qsTr("Mute or unmute"), icon: "volume-x", run: act(WebEngineView.ToggleMediaMute) },
            { text: qsTr("Save media"), icon: "download", run: act(WebEngineView.DownloadMediaToDisk) }, null);
        for (const s of r.spellCheckerSuggestions.slice(0, 4)) list.push({ text: s, icon: "check", run: () => v.replaceMisspelledWord(s) });
        if (r.isContentEditable) list.push(null, { text: qsTr("Undo"), icon: "undo-2", run: act(WebEngineView.Undo) }, { text: qsTr("Cut"), icon: "file", enabled: !!sel, run: act(WebEngineView.Cut) });
        if (sel) list.push({ text: qsTr("Copy"), icon: "copy", keys: "Ctrl+C", run: act(WebEngineView.Copy) });
        if (r.isContentEditable) list.push({ text: qsTr("Paste"), icon: "clipboard", keys: "Ctrl+V", run: act(WebEngineView.Paste) }, { text: qsTr("Select all"), icon: "type", run: act(WebEngineView.SelectAll) });
        if (r.isContentEditable && Vault.available && tab.origin) list.push({ id: "details", text: qsTr("Fill in my details"), icon: "user", run: () => tab.fillDetails() });
        if (!r.isContentEditable && sel) list.push({ id: "search", text: qsTr("Search for “%1”").arg(sel.length > 18 ? sel.slice(0, 18) + "…" : sel), icon: "search", run: () => openTab(Address.searchUrl(sel), false, tab.tabId) },
            Assistant.ready ? { id: "assistant", text: qsTr("Explain with the assistant"), icon: "sparkles", run: () => { assistantOpen = true; Assistant.ask(qsTr("Explain this:") + "\n\n" + sel.slice(0, 8000)); } } : undefined);
        if (!link && !image && !playable && !sel && !r.isContentEditable) list.push(
            { text: qsTr("Back"), icon: "arrow-left", enabled: tab.canGoBack, run: () => tab.goBack() }, { text: qsTr("Forward"), icon: "arrow-right", enabled: tab.canGoForward, run: () => tab.goForward() },
            { text: qsTr("Reload"), icon: "rotate-cw", run: () => tab.reload(false) }, null,
            { text: qsTr("Bookmark this page"), icon: "bookmark", run: toggleBookmark }, { id: "reader", text: qsTr("Reader view"), icon: "book-open-text", run: () => tab.toggleReader() }, { id: "translate", text: qsTr("Translate"), icon: "languages", run: translate }, { id: "pdf", text: qsTr("Save as PDF"), icon: "printer", run: savePdf },
            { id: "source", text: qsTr("View source"), icon: "file-code", enabled: /^https?:/.test(String(tab.url)), run: () => openTab("view-source:" + tab.url, false, tab.tabId) });
        const host = image || link ? Theme.bareHost(image ? media : link) : "";
        if (image && host && Shield.siteOf(media) !== Shield.siteOf(tab.url)) list.push(null, { id: "block", text: qsTr("Block %1 here").arg(host), icon: "ban", run: () => { SiteRules.set(Shield.siteOf(tab.url), new URL(media).hostname, "*", "block", tab.ephemeral); tab.reload(false); } });
        if (Prefs.developerTools) list.push(null, { id: "inspect", text: qsTr("Inspect"), icon: "code-xml", run: () => { openDevTools(); v.triggerWebAction(WebEngineView.InspectElement); } });
        popUp(tab, r.position.x, r.position.y, list);
    }

    // ---- dialogs ------------------------------------------------------------------------------------------
    Component { id: devTools; DevTools {} }
    ADialog {
        id: groupDialog
        property int tabId
        property string rename
        title: rename ? qsTr("Rename the group") : qsTr("Group"); confirmText: qsTr("Save"); canConfirm: groupName.text.trim() !== ""
        onConfirmed: rename ? win.tabs.renameGroup(rename, groupName.text) : win.tabs.setGroup(tabId, groupName.text)
        AField { id: groupName; width: parent.width; placeholderText: qsTr("Name of the group"); onAccepted: groupDialog.confirm() }
    }
    ADialog {
        id: translateDialog
        title: qsTr("Translate with Google?"); confirmText: qsTr("Translate")
        message: qsTr("Google fetches the page and shows a translated copy, so it learns the address. Pages behind a login cannot be translated this way.")
        onConfirmed: { Prefs.set("translateAgreed", true); win.translate(); }
    }
    ADialog {
        id: external
        property url target
        title: qsTr("Open another program?")
        confirmText: qsTr("Open")
        onConfirmed: App.openExternally(target)
    }
    function askExternal(url, from) {
        const scheme = String(url).replace(/:.*/, ""), app = App.handlerFor(url);
        if (["javascript", "aether", "file"].includes(scheme)) return;
        if (!app) { toast(qsTr("No program is set up for “%1” links").arg(scheme), "warning"); return; }
        if (external.opened) return; // a page cannot stack questions
        external.target = url;
        external.message = (String(from) ? qsTr("%1 wants to open this address with %2:").arg(Theme.bareHost(from)).arg(app) : qsTr("Open with %1:").arg(app)) + "\n\n" + String(url).slice(0, 300);
        external.open();
    }

    ADialog {
        id: scriptDialog
        property var request
        property int type
        confirmText: type === JavaScriptDialogRequest.DialogTypeBeforeUnload ? qsTr("Leave") : qsTr("OK")
        cancelText: type === JavaScriptDialogRequest.DialogTypeAlert ? "" : type === JavaScriptDialogRequest.DialogTypeBeforeUnload ? qsTr("Stay") : qsTr("Cancel")
        onConfirmed: { type === JavaScriptDialogRequest.DialogTypePrompt ? request.dialogAccept(promptField.text) : request.dialogAccept(); request = null; }
        onCancelled: { request?.dialogReject(); request = null; }
        AField { id: promptField; width: parent.width; visible: scriptDialog.type === JavaScriptDialogRequest.DialogTypePrompt; onAccepted: scriptDialog.confirm() }
    }
    function showScriptDialog(tab, request) {
        if (scriptDialog.request) { request.dialogReject(); return; }
        scriptDialog.request = request;
        scriptDialog.type = request.type;
        scriptDialog.title = request.type === JavaScriptDialogRequest.DialogTypeBeforeUnload ? qsTr("Leave this page?") : qsTr("%1 says").arg(Theme.bareHost(request.securityOrigin) || qsTr("This page"));
        scriptDialog.message = request.type === JavaScriptDialogRequest.DialogTypeBeforeUnload ? qsTr("Changes you made may not be saved.") : request.message;
        promptField.text = request.defaultText;
        tabs.setCurrent(tab.tabId);
        scriptDialog.open();
    }
    ADialog {
        id: login
        property var request
        title: qsTr("Sign in")
        confirmText: qsTr("Sign in")
        onConfirmed: { request.dialogAccept(user.text, password.text); request = null; password.clear(); }
        onCancelled: { request?.dialogReject(); request = null; password.clear(); }
        AField { id: user; width: parent.width; iconName: "user"; placeholderText: qsTr("User name") }
        AField { id: password; width: parent.width; iconName: "key"; placeholderText: qsTr("Password"); echoMode: TextInput.Password; onAccepted: login.confirm() }
    }
    function showLogin(tab, request) {
        if (login.request) { request.dialogReject(); return; }
        login.request = request;
        const plain = String(request.url).startsWith("http:");
        login.message = qsTr("%1 asks for a user name and password.").arg(request.proxyHost || Theme.bareHost(request.url)) + (plain ? " " + qsTr("The connection is not encrypted: others could read what you enter.") : "");
        user.clear(); password.clear();
        tabs.setCurrent(tab.tabId);
        login.open();
        user.forceActiveFocus();
    }
}
