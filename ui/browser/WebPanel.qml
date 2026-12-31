// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtWebEngine
import Aether.Core
import Aether.UI

Item {
    id: panel
    required property var win
    required property string address
    readonly property string own: win.profileName
    onOwnChanged: { box.active = false; box.active = true; } // another workspace has other sign-ins
    Row {
        id: bar
        height: 32; spacing: 2
        IconButton { width: 28; height: 28; iconSize: 15; iconName: "arrow-left"; tip: qsTr("Back"); enabled: box.item?.canGoBack ?? false; onClicked: box.item.goBack() }
        IconButton { width: 28; height: 28; iconSize: 15; iconName: "rotate-cw"; tip: qsTr("Reload"); onClicked: box.item?.reload() }
        IconButton { width: 28; height: 28; iconSize: 15; iconName: "house"; tip: qsTr("Start page of the app"); onClicked: if (box.item) box.item.url = panel.address }
        IconButton { width: 28; height: 28; iconSize: 15; iconName: "external-link"; tip: qsTr("Open in a tab"); onClicked: if (box.item) panel.win.openTab(box.item.url) }
        IconButton { width: 28; height: 28; iconSize: 15; iconName: (box.item?.audioMuted ?? false) ? "volume-x" : "volume-2"; tip: qsTr("Mute"); onClicked: if (box.item) box.item.audioMuted = !box.item.audioMuted }
        IconButton { width: 28; height: 28; iconSize: 15; iconName: "moon"; tip: qsTr("Close the app until it is opened again"); onClicked: { panel.win.dock = "control"; box.active = false; panel.parent.active = false; } }
    }
    Loader {
        id: box
        anchors { fill: parent; topMargin: 34 }
        sourceComponent: WebEngineView {
            id: web
            profile: Profiles.get(panel.own)
            property bool arrived: false // pages expect to stand on white
            onLoadProgressChanged: if (loadProgress > 30) arrived = true
            backgroundColor: arrived ? "white" : Theme.page
            settings {
                errorPageEnabled: true; fullScreenSupportEnabled: false; scrollAnimatorEnabled: Prefs.smoothScrolling
                webRTCPublicInterfacesOnly: Prefs.webrtcPublicOnly; localContentCanAccessRemoteUrls: false; hyperlinkAuditingEnabled: false
                playbackRequiresUserGesture: Prefs.blockAutoplay; unknownUrlSchemePolicy: WebEngineSettings.DisallowUnknownUrlSchemes; javascriptCanOpenWindows: true
            }
            Component.onCompleted: url = panel.address
            onNavigationRequested: request => {
                const scheme = String(request.url).split(":")[0].toLowerCase();
                if (!["http", "https", "about", "data", "blob"].includes(scheme) || request.isMainFrame && Prefs.blockDangerous && Shield.isDangerous(request.url)) request.reject();
            }
            onNewWindowRequested: request => { if (request.userInitiated) panel.win.openTab(request.requestedUrl); }
            onContextMenuRequested: request => {
                request.accepted = true;
                const link = String(request.linkUrl), act = a => () => web.triggerWebAction(a), at = web.mapToItem(panel.win.contentItem, request.position.x, request.position.y);
                panel.win.popUp(panel.win.contentItem, at.x, at.y, [link ? { text: qsTr("Open link in new tab"), icon: "plus", run: () => panel.win.openTab(link, true) } : undefined, link ? { text: qsTr("Copy link"), icon: "link", run: () => App.copyText(link) } : undefined,
                    { text: qsTr("Copy"), icon: "copy", enabled: request.selectedText !== "", run: act(WebEngineView.Copy) }, { text: qsTr("Paste"), icon: "clipboard", enabled: request.isContentEditable, run: act(WebEngineView.Paste) }].filter(e => e !== undefined));
            }
            onPermissionRequested: permission => {
                const kinds = Permissions.kindsOf(permission.permissionType), known = Permissions.decide(panel.own, permission.origin, kinds);
                if (known === "allow") permission.grant();
                else if (known === "block") permission.deny();
                else panel.win.toast(qsTr("%1 wants to %2").arg(Theme.bareHost(permission.origin)).arg(kinds.map(k => Permissions.label(k)).join(qsTr(" and "))), "info", qsTr("Allow"), () => { Permissions.remember(panel.own, permission.origin, kinds, true); permission.grant(); });
            }
        }
    }
}
