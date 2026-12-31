// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtWebEngine
import Aether.Core
import Aether.UI

// One tab: an internal page, or a web view with everything that can happen to
// it. State goes to the tab model, so that the window and sidebar need no
// access to the view.
Item {
    id: tab
    required property var win
    required property int tabId
    required property url url
    required property string title
    required property string profile
    required property string workspace
    required property bool loading
    required property bool muted
    required property bool audible
    required property bool protectedTab
    required property string state
    required property real lastActive
    required property var trail

    readonly property bool current: tabId === win.currentId
    // In a split view two tabs are on show; the current one has the keyboard.
    readonly property int pane: win.split.includes(win.currentId) ? win.split.indexOf(tabId) : -1
    readonly property bool shown: current || pane >= 0
    readonly property bool internal: String(url).startsWith("aether:")
    readonly property string pageName: internal ? String(url).replace(/^aether:\/*/, "").replace(/[/?#].*$/, "") : ""
    readonly property string pagePart: internal ? String(url).replace(/^aether:\/*[^/]*\/?/, "") : ""
    readonly property bool ephemeral: Profiles.isEphemeral(profile)
    readonly property WebEngineView view: loader.item as WebEngineView
    readonly property bool canGoBack: (view?.canGoBack ?? false) || (trail?.back?.length ?? 0) > 0
    readonly property bool canGoForward: (view?.canGoForward ?? false) || (trail?.forward?.length ?? 0) > 0
    property bool reading: false          // reader view is open
    property var logins: []               // user names saved for this site
    property var offered: null            // a login that could be saved: { origin, user, password }
    readonly property int progress: view?.loadProgress ?? 0
    property string hoveredLink
    property string awakeReason          // why it may not be suspended

    // What covers the page: { kind, title, text, ... } or null
    property var problem: null
    property var pendingCertificate: null
    property var asks: []                // open permission questions
    property var blockedPopups: []       // addresses

    function tell(role, value) { win.tabs.set(tabId, role, value); }

    // ---- commands ---------------------------------------------------------
    // A view forgets its history when it is closed, and the engine offers no way
    // to give it one. So the trail keeps what earlier views knew; stepping into
    // it starts a new view between the two halves.
    function entries(model) {
        const out = [];
        for (let i = 0; i < model.rowCount(); ++i) { const at = model.index(i, 0); out.push({ url: String(model.data(at, 256)), title: model.data(at, 257) }); }
        return out;
    }
    // The engine crashes when an answer from a page arrives while its view is
    // being taken down. So answers are counted, and a view goes when none is due.
    property int due: 0
    onViewChanged: due = 0
    function evaluate(code, done) {
        ++due;
        view.runJavaScript(code, WebEngineScript.ApplicationWorld, result => { if (!tab) return; --due; done(result); });
    }
    function whenQuiet(act) { if (!view || due <= 0) act(); else { quiet.acts.push(act); quiet.tries = 0; quiet.restart(); } }
    Timer {
        id: quiet
        property var acts: []
        property int tries: 0
        interval: 15
        // A page that hangs never answers; after a second it goes anyway.
        onTriggered: { if (tab.due > 0 && ++tries < 66) { restart(); return; } const now = acts; acts = []; now.forEach(a => a()); }
    }
    function goBack() { if (view?.canGoBack) view.goBack(); else travel(-1); }
    function goForward() { if (view?.canGoForward) view.goForward(); else travel(1); }
    function travel(step) { whenQuiet(() => changeView(step)); }
    function changeView(step) {
        const back = Array.from(trail?.back ?? []), forward = Array.from(trail?.forward ?? []);
        let seen = view ? entries(view.history.items) : [];
        if (!seen.length) seen = [{ url: String(url), title: title }]; // left before it had loaded
        const next = step < 0 ? back.pop() : forward.shift();
        if (!next) return;
        tell("trail", step < 0 ? { back: back, forward: seen.concat(forward).slice(0, 25) } : { back: back.concat(seen).slice(-25), forward: forward });
        renewing = true;
        tell("url", next.url);
        clearProblem();
        renewing = false;
    }
    property bool renewing: false
    readonly property string aheadScript: "(()=>{if(!/^https?:$/.test(location.protocol)||navigator.connection?.saveData||document.querySelector('script[type=speculationrules]'))return;"
        + "const not=['logout','log-out','log_out','logoff','signout','sign-out','sign_out','signoff','delete','remove','unsubscribe','cancel','/cart','/buy','/order','checkout','confirm','download','/edit','add-to','addto','vote'].map(w=>'[href*=\"'+w+'\" i]').join();"
        + "const s=document.createElement('script');s.type='speculationrules';s.textContent=JSON.stringify({prefetch:[{source:'document',eagerness:'moderate',where:{and:[{href_matches:{pathname:'/*',search:''}},{not:{selector_matches:'[download],[target],[rel~=nofollow],[onclick],[role=button],'+not}}]}}]});"
        + "document.head?.append(s)})()"
    readonly property string uid: App.uniqueId()
    // ---- media, and taking things off the page ------------------------------------
    function media(what, value, done) {
        if (!view || internal) { done?.(null); return; }
        evaluate(App.pageTool("media") + ";window.__aetherMedia" + (what ? `.act(${JSON.stringify(what)},${JSON.stringify(value ?? null)})` : ".state()"), r => done?.(r ?? null));
    }
    property bool picking: false
    property var picked: null            // { selector, count }
    function pick() {
        if (!view || internal) return;
        picked = null; picking = true;
        evaluate(App.pageTool("picker") + ";1", () => {});
        view.forceActiveFocus();
    }
    function endPick() { if (!picking) return; picking = false; picked = null; if (view) evaluate("window.__aetherPick?.end()", () => {}); }
    Timer {
        interval: 180; repeat: true; running: tab.picking && tab.shown
        onTriggered: tab.evaluate("window.__aetherPick?.result??null", r => { if (r?.cancelled) tab.endPick(); else if (JSON.stringify(r) !== JSON.stringify(tab.picked)) tab.picked = r; })
    }
    function widen() { evaluate("window.__aetherPick?.wider()", r => { if (r) tab.picked = r; }); }
    function pickAgain() { evaluate("window.__aetherPick?.again()", () => {}); picked = null; }
    function hidePicked() {
        const s = picked?.selector;
        if (!s) return;
        const rule = Shield.siteOf(url) + "##" + s;
        evaluate(`(()=>{const c=new CSSStyleSheet();c.replaceSync(${JSON.stringify(s + "{display:none!important}")});document.adoptedStyleSheets=[...document.adoptedStyleSheets,c];(window.__aetherHidden??={})[${JSON.stringify(s)}]=c})()`, () => {});
        endPick();
        if (!ephemeral) FilterLists.addCustomRule(rule);
        win.toast(ephemeral ? qsTr("Hidden until you leave the page") : qsTr("Removed from this site"), "good", qsTr("Undo"), () => {
            FilterLists.removeCustomRule(rule);
            if (tab?.view) tab.evaluate(`(()=>{const c=window.__aetherHidden?.[${JSON.stringify(s)}];document.adoptedStyleSheets=document.adoptedStyleSheets.filter(x=>x!==c)})()`, () => {});
        });
    }
    readonly property var siteWishes: ({ siteFast: Prefs.siteFast, ytQuality: Prefs.ytQuality, ytSpeed: Prefs.ytSpeed, ytTheatre: Prefs.ytTheatre, ytShorts: Prefs.ytShorts, ytComments: Prefs.ytComments, ytRelated: Prefs.ytRelated, ytHome: Prefs.ytHome,
        ytEndCards: Prefs.ytEndCards, ytNext: Prefs.ytNext, ytAsks: Prefs.ytAsks, xTrends: Prefs.xTrends, xPromos: Prefs.xPromos, xCounts: Prefs.xCounts, xWide: Prefs.xWide, xFollowing: Prefs.xFollowing, chatWide: Prefs.chatWide })
    function siteTool(target) {
        const host = String(target).replace(/^[a-z-]+:\/\/(?:[^@/]*@)?/i, "").replace(/[:/?#].*$/, "").toLowerCase();
        return /(^|\.)(youtube|x|twitter|chatgpt|claude|openai)\.(com|ai)$|^gemini\.google\.com$/.test(host) ? `(${App.pageTool("sites")})(${JSON.stringify(siteWishes)},${JSON.stringify(host)})` : "";
    }
    // What a later session needs: the steps of this view added to the trail.
    function wholeTrail() {
        if (!view || internal) return trail;
        return { back: Array.from(trail?.back ?? []).concat(entries(view.history.backItems).reverse()).slice(-25),
                 forward: entries(view.history.forwardItems).concat(Array.from(trail?.forward ?? [])).slice(0, 25) };
    }
    // A small picture for the preview at the pointer; at most one every few seconds.
    property real snapped: 0
    function snap() {
        if (!Prefs.tabPreviews || !shown || !win.visible || width < 100 || Date.now() - snapped < 4000) return;
        const item = view ?? pageLoader;
        snapped = Date.now();
        item.grabToImage(r => { if (tab) tab.win.keepThumb(tab.tabId, r); }, Qt.size(552, Math.round(552 * height / width)));
    }
    Timer { id: snapSoon; interval: 600; onTriggered: { tab.snapped = 0; tab.snap(); } }
    onLoadingChanged: if (!loading && !internal) snapSoon.restart()
    function toggleReader() {
        if (!view || internal) return;
        const look = { back: String(Theme.page), ink: String(Theme.text), link: String(Theme.accentText), size: Prefs.readerSize, serif: Prefs.readerFont === "serif" };
        evaluate("window.__aetherReader=" + JSON.stringify(look) + ";" + App.readerScript(), r => {
            tab.reading = r === "open";
            if (r !== "open" && r !== "closed") tab.win.toast(qsTr("There is no article on this page"), "info");
        });
    }

    // ---- logins ---------------------------------------------------------------
    readonly property string origin: { const m = String(url).match(/^https?:\/\/[^/?#]+/); return m ? m[0].toLowerCase() : ""; }
    function findLogins() {
        logins = [];
        if (!origin || !Vault.available || !view) return;
        const asked = origin;
        evaluate("!!window.__aetherLogin?.present()", there => {
            if (there) Vault.logins(asked, list => { if (tab && tab.origin === asked) tab.logins = list; });
        });
    }
    function fillLogin(user) {
        const asked = origin;
        Vault.password(asked, user, password => {
            if (!password || !tab.view || tab.origin !== asked) return;
            tab.view.runJavaScript(`location.origin===${JSON.stringify(asked)}&&window.__aetherLogin?.fill(${JSON.stringify(user)},${JSON.stringify(password)})`, WebEngineScript.ApplicationWorld);
        });
    }
    function fillDetails() {
        const asked = origin;
        Vault.details(details => {
            if (!tab?.view || tab.origin !== asked) return;
            if (!Object.keys(details).length) { tab.win.openPage("settings/passwords"); tab.win.toast(qsTr("Enter your details here first"), "info"); return; }
            evaluate(`location.origin===${JSON.stringify(asked)}?window.__aetherForm?.fill(${JSON.stringify(details)}):0`, count => { if (!count) tab.win.toast(qsTr("There is no matching field in this form"), "info"); });
        });
    }
    // A form was sent: offer to keep what was typed.
    function takeLogin() {
        if (!view || ephemeral || !Prefs.savePasswords || !Vault.available || !origin || Prefs.neverSavePasswords.includes(origin)) return;
        const from = origin;
        evaluate("window.__aetherLogin?.take()", entry => {
            if (!entry?.password) return;
            Vault.password(from, entry.user, known => { if (known !== entry.password && tab) tab.offered = { origin: from, user: entry.user, password: entry.password, isNew: !known }; });
        });
    }

    // Checked before the view hears of the address: it ignores one it already has.
    function isDangerous(target) {
        if (!Shield.isDangerous(target)) return false;
        problem = { kind: "danger", url: target, icon: "shield-alert", title: qsTr("Dangerous site"),
            text: qsTr("%1 is on a list of sites that spread malware or cheat visitors. AETHER did not open it.").arg(Theme.bareHost(target)), detail: "" };
        return true;
    }
    function navigate(target) {
        clearProblem();
        if (view && isDangerous(target)) return;
        if (view && !String(target).startsWith("aether:")) view.url = target;
        else whenQuiet(() => tell("url", target)); // our own pages take the place of the view
    }
    function reload(hard) {
        if (problem?.kind === "crash" || problem?.kind === "load" || problem?.kind === "https") {
            const target = problem.url || url;
            clearProblem();
            if (view) { view.url = target; view.reload(); }
        } else if (view) {
            view.triggerWebAction(hard ? WebEngineView.ReloadAndBypassCache : WebEngineView.Reload);
        }
    }
    function clearProblem() {
        if (pendingCertificate) { pendingCertificate.rejectCertificate(); pendingCertificate = null; }
        problem = null;
    }
    function setZoom(factor) {
        if (!view) return;
        view.zoomFactor = Math.max(0.25, Math.min(5, Math.round(factor * 100) / 100));
        if (!ephemeral) Library.setZoom(view.url, view.zoomFactor);
        win.showZoom(view.zoomFactor);
    }
    function answer(ask, allow, always) {
        if (always) Permissions.remember(profile, ask.origin, ask.kinds, allow);
        if (allow) ask.accept(); else ask.reject();
        asks = asks.filter(a => a !== ask);
    }
    // For the processor limit: paused, but not taken out of memory.
    function calm() {
        if (!view || internal || shown || view.lifecycleState !== WebEngineView.LifecycleState.Active) return false;
        if (protectedTab || view.loading || view.recentlyAudible || Downloads.isDownloading(view) || view.recommendedState === WebEngineView.LifecycleState.Active) return false;
        view.lifecycleState = WebEngineView.LifecycleState.Frozen;
        return true;
    }
    function applyState(next) {
        if (!view || shown || view.lifecycleState === next) return;
        view.lifecycleState = next;
    }

    // ---- suspension ---------------------------------------------------------
    // now: put it to sleep at once. done(reason) tells why not, or "".
    function considerSuspension(now, done) {
        if (!view || internal) return;
        const facts = {
            idleMinutes: (Date.now() - lastActive) / 60000, visible: shown, loading: view.loading,
            audible: view.recentlyAudible, downloading: Downloads.isDownloading(view), protected: protectedTab,
            busy: view.lifecycleState === WebEngineView.LifecycleState.Active && view.recommendedState === WebEngineView.LifecycleState.Active,
            unsavedInput: false
        };
        let verdict = Suspension.evaluate(facts, now);
        const finish = () => { awakeReason = verdict.reason; applyState(verdict.state); if (done) done(verdict.reason); };
        if (verdict.state === 0 || view.lifecycleState !== WebEngineView.LifecycleState.Active) return finish();
        evaluate("window.__aetherTyped?[...window.__aetherTyped].some(e=>e.isConnected&&(e.value||e.textContent)):false", typed => {
                if (tab.shown || !tab.view) return;
                facts.unsavedInput = !!typed;
                verdict = Suspension.evaluate(facts, now);
                finish();
            });
    }

    visible: shown
    height: parent?.height ?? 0
    x: pane === 1 ? win.splitAt + 4 : 0
    width: (parent?.width ?? 0) - (pane < 0 ? 0 : pane === 0 ? parent.width - win.splitAt + 4 : win.splitAt + 4)
    onShownChanged: {
        if (!shown) return;
        awakeReason = "";
        if (view) view.lifecycleState = WebEngineView.LifecycleState.Active;
    }
    Component.onCompleted: win.register(tabId, tab)
    Component.onDestruction: win?.unregister(tabId)

    // ---- internal pages ---------------------------------------------------
    Loader {
        id: pageLoader
        anchors.fill: parent
        active: tab.internal && tab.shown
        source: {
            if (!tab.internal) return "";
            const pages = { newtab: "NewTabPage", history: "HistoryPage", bookmarks: "BookmarksPage", downloads: "DownloadsPage", reading: "ReadingPage",
                            shield: "ShieldPage", performance: "PerformancePage", settings: "SettingsPage" };
            return "../pages/" + (pages[tab.pageName] ?? "NewTabPage") + ".qml";
        }
        onLoaded: { item.tab = tab; tab.tell("title", item.title); if (tab.current) item.forceActiveFocus(); pageArrives.play(); }
        Enter { id: pageArrives; item: pageLoader; rise: 8 }
    }

    // ---- web view -----------------------------------------------------------
    Loader {
        id: loader
        anchors.fill: parent
        active: !tab.internal && !tab.renewing && (tab.shown || tab.state !== "unloaded" || !Prefs.lazyRestore)
        sourceComponent: WebEngineView {
            id: web
            profile: Profiles.get(tab.profile)
            // Pages expect to stand on white. Until one arrives, the dark window shows.
            property bool arrived: false
            property bool opening: true // the address this view was made for is still on its way
            onLoadProgressChanged: if (loadProgress > 30) arrived = true
            backgroundColor: arrived ? "white" : Theme.page
            audioMuted: tab.muted
            visible: !tab.problem
            onActiveFocusChanged: if (activeFocus && !tab.current && tab.pane >= 0) tab.win.tabs.setCurrent(tab.tabId)
            settings {
                errorPageEnabled: false
                fullScreenSupportEnabled: true
                pdfViewerEnabled: true
                pluginsEnabled: true // needed by the PDF viewer, nothing else exists
                screenCaptureEnabled: true
                scrollAnimatorEnabled: Prefs.smoothScrolling
                forceDarkMode: Prefs.forceDarkPages && Theme.dark
                webRTCPublicInterfacesOnly: Prefs.webrtcPublicOnly
                localContentCanAccessRemoteUrls: false
                dnsPrefetchEnabled: Prefs.dnsMode !== "system" // names then go to the chosen provider only
                backForwardCacheEnabled: true
                playbackRequiresUserGesture: Prefs.blockAutoplay
                hyperlinkAuditingEnabled: false
                unknownUrlSchemePolicy: WebEngineSettings.DisallowUnknownUrlSchemes
                // New windows always arrive at onNewWindowRequested, which decides.
                javascriptCanOpenWindows: true
            }
            Component.onCompleted: {
                tab.tell("state", "active");
                if (!tab.win.adopting && !tab.isDangerous(tab.url)) { prepare(tab.url); url = tab.url; }
            }

            // Everything that has to be in place before the page starts.
            function prepare(target) {
                Shield.beginPage(target, tab.ephemeral, tab.ephemeral && Prefs.privateStrict ? "strict" : Workspaces.get(tab.workspace).shield ?? "");
                settings.javascriptEnabled = Shield.javaScriptAllowed(target);
                const scripts = [{
                    name: "aether-input", injectionPoint: WebEngineScript.DocumentCreation, worldId: WebEngineScript.ApplicationWorld,
                    // Notes fields the user typed into, so the tab is not put to sleep.
                    sourceCode: "window.__aetherTyped=new Set();addEventListener('input',e=>{if(e.isTrusted&&e.target.type!=='search')__aetherTyped.add(e.target)},true);addEventListener('submit',()=>__aetherTyped.clear(),true)"
                }];
                if (Vault.available) scripts.push({ name: "aether-login", injectionPoint: WebEngineScript.DocumentCreation, worldId: WebEngineScript.ApplicationWorld, sourceCode: App.loginScript() });
                // Links of the same site are fetched when the pointer rests on them, so the click finds them there.
                // Only plain addresses: nothing with a query, and nothing that sounds as if it did something.
                if (Prefs.loadAhead) scripts.push({ name: "aether-ahead", injectionPoint: WebEngineScript.DocumentReady, worldId: WebEngineScript.ApplicationWorld, sourceCode: tab.aheadScript });
                const blur = Shield.levelFor(target) === "off" ? "" : Shield.fingerprintScript();
                if (blur) scripts.push({ name: "aether-fingerprint", injectionPoint: WebEngineScript.DocumentCreation, worldId: WebEngineScript.MainWorld, runsOnSubFrames: true, sourceCode: blur });
                userScripts.collection = scripts;
                place("calls", WebEngineScript.MainWorld, target, Shield.pageScript(target));
                place("hide", WebEngineScript.ApplicationWorld, target, Shield.cosmeticScript(target));
                place("site", WebEngineScript.MainWorld, target, tab.siteTool(target));
            }
            // Scripts for one site. When a link leads to another site, its process
            // already has the scripts of this view, too early to know the site. What
            // is set on the profile still reaches it. So they wait there until the
            // page has loaded, and check that they are on the right one.
            function place(kind, world, target, code) {
                const all = profile.userScripts, name = "aether-" + kind + "-" + tab.uid;
                for (const old of all.find(name)) all.remove(old);
                if (!code) return;
                const host = String(target).replace(/^[a-z-]+:\/\/(?:[^@/]*@)?/i, "").replace(/[:/?#].*$/, "").toLowerCase();
                const script = WebEngine.script();
                script.name = name; script.worldId = world; script.injectionPoint = WebEngineScript.DocumentCreation;
                script.sourceCode = `if(location.hostname===${JSON.stringify(host)}){${code}}`;
                all.insert(script);
            }
            function unplace() { place("calls"); place("hide"); place("site"); }
            Component.onDestruction: unplace()
            function hideGeneric() {
                if (!Prefs.cosmeticFiltering || !Shield.siteOf(url)) return;
                const page = url;
                tab.evaluate(Shield.collectorScript(), found => {
                    if (!found || web.url !== page) return;
                    const script = Shield.genericScript(page, found);
                    if (script) web.runJavaScript(script, WebEngineScript.ApplicationWorld);
                });
            }
            Timer { id: again; property url target; interval: 50; onTriggered: { web.url = target; web.reload(); } }
            Timer { id: later; property int round: 0; interval: 1800; onTriggered: { web.hideGeneric(); if (++round < 3) { interval *= 2; restart(); } } }

            onUrlChanged: {
                if (String(url) === "") return;
                tab.tell("url", url);
                if (loading) return; // from here on: navigation within the page
                if (!tab.ephemeral) Library.visit(url, title);
                tab.takeLogin();
                tab.findLogins();
                tab.win.trailChanged(tab.tabId);
            }
            onTitleChanged: { tab.tell("title", title); if (!tab.ephemeral) Library.retitle(url, title); }
            onIconChanged: tab.tell("icon", icon)
            onRecentlyAudibleChanged: tab.tell("audible", recentlyAudible)
            onLinkHovered: link => tab.hoveredLink = link
            onLifecycleStateChanged: tab.tell("state", ["active", "frozen", "discarded"][lifecycleState])
            onLoadingChanged: info => {
                tab.tell("loading", info.status === WebEngineView.LoadStartedStatus);
                if (info.status === WebEngineView.LoadStartedStatus) {
                    if (!tab.pendingCertificate) tab.problem = null;
                    tab.asks.forEach(a => a.reject());
                    tab.asks = []; tab.blockedPopups = []; tab.logins = []; tab.reading = false; tab.picking = false; tab.picked = null;
                } else if (info.status === WebEngineView.LoadSucceededStatus
                           // The site answered with a page of its own, such as “not found” or a CAPTCHA.
                           || info.status === WebEngineView.LoadFailedStatus && info.errorDomain === WebEngineLoadingInfo.HttpStatusCodeDomain) {
                    zoomFactor = Library.zoomFor(url);
                    if (!tab.ephemeral) Library.visit(url, title);
                    hideGeneric();
                    unplace();
                    later.round = 0; later.interval = 1800; later.restart();
                    App.pageShown();
                    tab.findLogins();
                    tab.win.trailChanged(tab.tabId);
                    if (App.tracing) tab.evaluate("(()=>{const n=performance.getEntriesByType('navigation')[0];if(!n)return '';const p=performance.getEntriesByName('first-contentful-paint')[0],r=performance.getEntriesByType('resource'),d=r.filter(e=>e.domainLookupEnd>e.domainLookupStart).map(e=>e.domainLookupEnd-e.domainLookupStart);return JSON.stringify({dns:n.domainLookupEnd-n.domainLookupStart,connect:n.connectEnd-n.connectStart,ttfb:n.responseStart,fcp:p?p.startTime:null,dcl:n.domContentLoadedEventEnd,load:n.loadEventStart,requests:r.length,protocol:n.nextHopProtocol,worstDns:Math.max(0,...d)})})()", s => App.tracePage(url, s));
                } else if (info.status === WebEngineView.LoadFailedStatus && info.errorCode !== -3 && !tab.pendingCertificate && !info.isDownload) {
                    if (info.errorDomain === WebEngineView.DnsErrorDomain && App.retryWithSystemDns(info.url)) { again.target = info.url; again.restart(); return; }
                    if (Shield.wasUpgraded(info.url))
                        tab.problem = { kind: "https", url: info.url, icon: "lock-open", title: qsTr("No secure connection"),
                            text: qsTr("%1 could not be opened over HTTPS. Without encryption, others on the network can read and change what you see and send.").arg(info.url.host ?? Theme.bareHost(info.url)), detail: info.errorString };
                    else
                        tab.problem = { kind: "load", url: info.url, icon: "network", title: qsTr("This page could not be opened"),
                            text: explain(info.errorDomain, Theme.bareHost(info.url)), detail: info.errorString };
                }
            }
            function explain(domain, host) {
                if (domain === WebEngineView.DnsErrorDomain) return qsTr("The address “%1” was not found. Check the spelling and your connection.").arg(host);
                if (domain === WebEngineView.CertificateErrorDomain) return qsTr("%1 could not prove its identity.").arg(host);
                return qsTr("%1 did not answer, or the connection was interrupted.").arg(host);
            }

            onNavigationRequested: request => {
                const target = String(request.url), scheme = target.slice(0, target.indexOf(":")).toLowerCase();
                if (["http", "https", "about", "data", "blob", "file", "view-source", "chrome-extension", "chrome", "devtools"].indexOf(scheme) < 0) {
                    request.reject();
                    if (request.isMainFrame && scheme !== "aether") tab.win.askExternal(request.url, url);
                    return;
                }
                // Chromium's own pages open only when asked for by address, never from a site.
                if (scheme === "chrome" && request.navigationType !== WebEngineNavigationRequest.TypedNavigation
                    && request.navigationType !== WebEngineNavigationRequest.ReloadNavigation && !String(url).startsWith("chrome:")) { request.reject(); return; }
                if (!request.isMainFrame) return;
                if (tab.isDangerous(request.url)) { request.reject(); return; }
                const fromWeb = String(url).startsWith("http");
                const unasked = !request.userInitiated && (request.navigationType === WebEngineNavigationRequest.OtherNavigation
                    || request.navigationType === WebEngineNavigationRequest.RedirectNavigation || request.navigationType === WebEngineNavigationRequest.LinkClickedNavigation);
                if (fromWeb && unasked && String(request.url) !== tab.allowOnce && Shield.isUnwantedNavigation(request.url, url, false)) {
                    request.reject();
                    Shield.countNavigation(request.url, url, false, tab.ephemeral);
                    tab.win.toast(qsTr("Stopped a redirect to %1").arg(Theme.bareHost(request.url)), "info", qsTr("Open anyway"),
                                  () => { tab.allowOnce = target; web.url = target; });
                    return;
                }
                // Going somewhere new ends the way forward an earlier view left.
                if (tab.trail?.forward?.length && !web.opening && request.navigationType !== WebEngineNavigationRequest.BackForwardNavigation
                    && request.navigationType !== WebEngineNavigationRequest.ReloadNavigation) tab.tell("trail", { back: tab.trail.back ?? [], forward: [] });
                web.opening = false;
                if (fromWeb) tab.takeLogin();
                prepare(request.url);
            }
            onNewWindowRequested: request => {
                const allowed = SiteRules.exact(Shield.siteOf(url), "*", "popup") === "allow";
                const target = request.requestedUrl;
                if (Prefs.blockPopups && Shield.levelFor(url) !== "off" && !allowed
                        && (!request.userInitiated || Shield.isUnwantedNavigation(target, url, true))) {
                    Shield.countNavigation(target, url, true, tab.ephemeral);
                    tab.blockedPopups = tab.blockedPopups.concat([String(target)]);
                    return;
                }
                tab.win.adopt(request, tab);
            }
            onPrintRequested: tab.win.toast(qsTr("This page wants to be printed"), "info", qsTr("Save as PDF"), () => { if (tab) tab.win.savePdf(tab); })
            onWindowCloseRequested: tab.win.closeTab(tab.tabId)
            onFullScreenRequested: request => { tab.win.setPageFullscreen(request.toggleOn); request.accept(); }
            onContextMenuRequested: request => { request.accepted = true; tab.win.showPageMenu(tab, request); }
            onRenderProcessTerminated: status => {
                tab.due = 0; // it will not answer any more
                if (status === WebEngineView.NormalTerminationStatus) return;
                tab.problem = { kind: "crash", url: url, icon: "zap", title: qsTr("This page stopped working"),
                                text: qsTr("Its process ended unexpectedly. The rest of the browser is not affected.") };
            }
            onCertificateError: error => {
                if (!error.isMainFrame) { error.rejectCertificate(); return; }
                error.defer();
                tab.pendingCertificate = error;
                tab.problem = { kind: "certificate", url: error.url, icon: "shield-alert", title: qsTr("This connection is not private"),
                    text: qsTr("%1 presented a certificate that cannot be trusted. Someone may be trying to impersonate the site, or it is set up wrongly.").arg(Theme.bareHost(error.url)),
                    detail: error.description, overridable: error.overridable };
            }
            onPermissionRequested: permission => {
                const kinds = Permissions.kindsOf(permission.permissionType);
                const known = Permissions.decide(tab.profile, permission.origin, kinds);
                if (known === "allow") permission.grant();
                else if (known === "block") permission.deny();
                else tab.asks = tab.asks.concat([{ origin: permission.origin, kinds: kinds, icon: tab.win.permissionIcon(kinds[0]),
                    text: kinds.map(k => Permissions.label(k)).join(qsTr(" and ")), accept: () => permission.grant(), reject: () => permission.deny(), lasting: true }]);
            }
            // The desktop's own dialog lets the user choose what is shared.
            onDesktopMediaRequested: request => request.selectScreen(request.screensModel.index(0, 0))
            onFileSystemAccessRequested: request => {
                const write = request.accessFlags & WebEngineFileSystemAccessRequest.Write;
                tab.asks = tab.asks.concat([{ origin: request.origin, kinds: [], icon: "folder", lasting: false,
                    text: (write ? qsTr("change %1") : qsTr("read %1")).arg(App.localPath(request.filePath) || request.filePath), accept: () => request.accept(), reject: () => request.reject() }]);
            }
            onJavaScriptDialogRequested: request => { request.accepted = true; tab.win.showScriptDialog(tab, request); }
            onAuthenticationDialogRequested: request => { request.accepted = true; tab.win.showLogin(tab, request); }
        }
    }
    property string allowOnce

    // ---- problems -----------------------------------------------------------
    Rectangle {
        anchors.fill: parent
        visible: !!tab.problem
        color: Theme.page
        readonly property color mood: tab.problem?.kind === "certificate" || tab.problem?.kind === "danger" ? Theme.bad : Theme.accent
        Glow { anchors.horizontalCenter: parent.horizontalCenter; y: parent.height * 0.3 - height / 2; width: Math.max(700, parent.width * 0.8); height: 620; color: Qt.alpha(parent.mood, Theme.dark ? 0.20 : 0.13) }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons } // nothing reaches the page behind
        Column {
            width: Math.min(parent.width - 60, 520)
            anchors.centerIn: parent
            spacing: Theme.gap3
            AGlass {
                width: 68; height: 68; radius: 21
                AIcon { anchors.centerIn: parent; size: 28; name: tab.problem?.icon ?? ""; color: ["certificate", "danger"].includes(tab.problem?.kind) ? Theme.bad : Theme.accentText }
            }
            AText { width: parent.width; text: tab.problem?.title ?? ""; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; wrapMode: Text.Wrap }
            AText { width: parent.width; text: tab.problem?.text ?? ""; color: Theme.textMuted; wrapMode: Text.Wrap; lineHeight: 1.35; maximumLineCount: 8 }
            AText { width: parent.width; visible: text !== ""; text: tab.problem?.detail ?? ""; color: Theme.textFaint; font { family: Theme.mono; pixelSize: Theme.small } wrapMode: Text.Wrap; maximumLineCount: 4 }
            Row {
                topPadding: 8; spacing: Theme.gap2
                AButton {
                    visible: tab.problem?.kind === "certificate" || tab.problem?.kind === "danger"; kind: "primary"; text: qsTr("Back to safety")
                    onClicked: { tab.clearProblem(); if (tab.canGoBack) tab.goBack(); else tab.win.closeTab(tab.tabId); }
                }
                AButton { visible: tab.problem?.kind !== "certificate" && tab.problem?.kind !== "danger"; kind: "primary"; iconName: "rotate-cw"; text: qsTr("Try again"); onClicked: tab.reload(false) }
                AButton {
                    visible: tab.problem?.kind === "https"; text: qsTr("Continue without encryption")
                    onClicked: {
                        const plain = String(tab.problem.url).replace(/^https:/, "http:");
                        Shield.allowHttp(new URL(String(tab.problem.url)).hostname);
                        tab.navigate(plain);
                    }
                }
                AButton {
                    visible: tab.problem?.kind === "danger"; kind: "danger"; text: qsTr("Open anyway")
                    onClicked: { const to = tab.problem.url; Shield.allowDangerous(to); tab.problem = null; tab.navigate(to); }
                }
                AButton {
                    visible: tab.problem?.kind === "certificate" && !!tab.problem.overridable; kind: "danger"; text: qsTr("Continue anyway")
                    onClicked: { const e = tab.pendingCertificate; tab.pendingCertificate = null; tab.problem = null; e.acceptCertificate(); }
                }
            }
        }
    }

    // ---- questions from the page ----------------------------------------------
    Column {
        anchors { top: parent.top; topMargin: 10; horizontalCenter: parent.horizontalCenter }
        spacing: 8
        Notice {
            visible: tab.picking
            iconName: "crosshair"
            text: !tab.picked ? qsTr("Click what you want to remove. Esc ends it.") : tab.picked.count > 1 ? qsTr("Remove these %1 parts from this site?").arg(tab.picked.count) : qsTr("Remove this from the site?")
            actions: tab.picked ? [{ text: qsTr("Remove"), primary: true, run: () => tab.hidePicked() }, { text: qsTr("Wider"), run: () => tab.widen() }, { text: qsTr("Other"), run: () => tab.pickAgain() }, { icon: "x", run: () => tab.endPick() }] : [{ icon: "x", run: () => tab.endPick() }]
        }
        Repeater {
            model: tab.asks
            Notice {
                id: ask
                required property var modelData
                iconName: modelData.icon
                text: qsTr("%1 wants to %2").arg(Theme.bareHost(modelData.origin)).arg(modelData.text)
                actions: [
                    { text: qsTr("Allow"), primary: true, run: () => tab.answer(ask.modelData, true, ask.modelData.lasting) },
                    ...(ask.modelData.lasting ? [{ text: qsTr("Only now"), run: () => tab.answer(ask.modelData, true, false) }] : []),
                    { text: qsTr("Block"), run: () => tab.answer(ask.modelData, false, ask.modelData.lasting) }]
            }
        }
        Notice {
            visible: !!tab.offered
            iconName: "key-round"
            text: tab.offered ? (tab.offered.isNew ? qsTr("Save the password of %1 for %2?") : qsTr("Update the password of %1 for %2?")).arg(tab.offered.user || qsTr("this login")).arg(Theme.bareHost(tab.offered.origin)) : ""
            actions: [
                { text: qsTr("Save"), primary: true, run: () => { const o = tab.offered; tab.offered = null; Vault.save(o.origin, o.user, o.password, error => tab.win.toast(error ? qsTr("The password was not saved: %1").arg(error) : qsTr("Password saved"), error ? "warning" : "good")); } },
                { text: qsTr("Never here"), run: () => { Prefs.set("neverSavePasswords", Array.from(Prefs.neverSavePasswords).concat([tab.offered.origin])); tab.offered = null; } },
                { icon: "x", run: () => tab.offered = null }]
        }
        Notice {
            visible: tab.blockedPopups.length > 0
            iconName: "ban"
            text: tab.blockedPopups.length === 1 ? qsTr("Blocked a pop-up from %1").arg(Theme.bareHost(tab.blockedPopups[0])) : qsTr("Blocked %1 pop-ups").arg(tab.blockedPopups.length)
            actions: [
                { text: qsTr("Open"), run: () => { const list = tab.blockedPopups; tab.blockedPopups = []; list.filter(u => /^https?:/.test(u)).slice(0, 5).forEach(u => tab.win.openTab(u, true)); } },
                { text: qsTr("Always allow here"), run: () => { SiteRules.set(Shield.siteOf(tab.url), "*", "popup", "allow", tab.ephemeral); tab.blockedPopups = []; tab.reload(false); } },
                { icon: "x", run: () => tab.blockedPopups = [] }]
        }
    }
}
