// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

Rectangle {
    id: page
    property string title: qsTr("Settings")
    property var tab
    readonly property var win: tab?.win
    readonly property string part: tab?.pagePart || "appearance"
    readonly property var parts: [
        { id: "appearance", name: qsTr("Appearance"), icon: "palette", file: "AppearanceSettings" },
        { id: "layout", name: qsTr("Layout"), icon: "panel-top", file: "LayoutSettings" },
        { id: "newtab", name: qsTr("New tab page"), icon: "layout-grid", file: "NewtabSettings" },
        { id: "sites", name: qsTr("Sites and media"), icon: "play", file: "SitesSettings" },
        { id: "import", name: qsTr("Import"), icon: "download", file: "ImportSettings" },
        { id: "general", name: qsTr("General"), icon: "sliders-horizontal", file: "GeneralSettings" },
        { id: "search", name: qsTr("Search engines"), icon: "search", file: "SearchSettings" },
        { id: "privacy", name: qsTr("Privacy"), icon: "eye-off", file: "PrivacySettings" },
        { id: "passwords", name: qsTr("Passwords"), icon: "key-round", file: "PasswordSettings" },
        { id: "shield", name: qsTr("AETHER Shield"), icon: "shield", file: "ShieldSettings" },
        { id: "scripts", name: qsTr("Script permissions"), icon: "file-code", file: "ScriptSettings" },
        { id: "performance", name: qsTr("Performance"), icon: "gauge", file: "PerformanceSettings" },
        { id: "downloads", name: qsTr("Downloads"), icon: "download", file: "DownloadSettings" },
        { id: "workspaces", name: qsTr("Workspaces"), icon: "layers", file: "WorkspaceSettings" },
        { id: "sessions", name: qsTr("Sessions"), icon: "square-stack", file: "SessionSettings" },
        { id: "assistant", name: qsTr("Assistant"), icon: "sparkles", file: "AssistantSettings" },
        { id: "extensions", name: qsTr("Extensions"), icon: "puzzle", file: "ExtensionSettings" },
        { id: "shortcuts", name: qsTr("Keyboard shortcuts"), icon: "keyboard", file: "ShortcutSettings" },
        { id: "advanced", name: qsTr("Advanced"), icon: "wrench", file: "AdvancedSettings" },
        { id: "about", name: qsTr("About AETHER"), icon: "info", file: "AboutSettings" }]
    readonly property var current: parts.find(p => p.id === part || p.file.toLowerCase() === part + "settings") ?? parts[0]
    property Item chosen: null
    readonly property var hits: { const words = search.text.trim().toLowerCase().split(/\s+/).filter(Boolean); return words.length ? SettingsIndex.entries.filter(e => { const t = (e.label + " " + (parts.find(p => p.file === e.file)?.name ?? "")).toLowerCase(); return words.every(w => t.includes(w)); }).slice(0, 14) : []; }
    // Scrolls to the row that was searched for.
    function reveal() {
        const look = item => { for (const c of item.children) { if ((c.label === Theme.wanted || c.title === Theme.wanted) && c.visible) return c; const deep = look(c); if (deep) return deep; } return null; };
        const row = Theme.wanted && loader.item ? look(loader.item) : null;
        if (row) scroll.to = Math.max(0, Math.min(flick.contentHeight - flick.height, row.mapToItem(flick.contentItem, 0, 0).y - 120));
        if (row) scroll.restart();
        if (Theme.wanted) dim.restart();
    }
    NumberAnimation { id: scroll; target: flick; property: "contentY"; duration: Theme.slow; easing.type: Theme.ease }
    Timer { id: dim; interval: 2600; onTriggered: Theme.wanted = "" }
    Connections { target: Theme; function onWantedChanged() { Qt.callLater(page.reveal); } }
    readonly property var groups: [{ name: qsTr("Look and use"), ids: ["appearance", "layout", "newtab", "sites", "general", "import", "search", "workspaces", "sessions", "shortcuts"] }, { name: qsTr("Privacy and security"), ids: ["privacy", "shield", "scripts", "passwords"] },
        { name: qsTr("System"), ids: ["performance", "downloads", "extensions", "assistant", "advanced", "about"] }]
    readonly property bool narrow: width < 720
    readonly property bool folded: width < 640 // no room beside the page: the sections become a list to drop down
    color: Theme.sheet; radius: Theme.glassy ? Theme.radiusSheet : 0
    Glow { x: (parent.width - width) / 2; y: -height * 0.62; width: Math.max(900, parent.width * 0.9); height: 620; opacity: 0.55 }
    Image { anchors.fill: parent; visible: !Theme.strong; source: "qrc:/grain.png"; fillMode: Image.Tile; opacity: Theme.dark ? 0.4 : 0.25 }

    Flickable {
        id: navArea
        x: page.folded ? 16 : 20; width: page.folded ? parent.width - 32 : page.narrow ? 170 : 220; height: page.folded ? Math.min(contentHeight, parent.height * 0.6) : parent.height; contentHeight: page.folded ? nav.height + 32 : nav.height + 60; clip: true; boundsBehavior: Flickable.StopAtBounds
    AGlass { // under the chosen section; it glides to the next
        id: lens
        property bool moves: false
        visible: page.chosen !== null
        y: page.chosen ? nav.y + page.chosen.parent.y + page.chosen.y : 0; width: nav.width; height: 36; radius: Theme.radius; hovered: true
        Behavior on y { enabled: lens.moves; NumberAnimation { duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: 0.8 } }
        Timer { interval: 300; running: lens.visible; onTriggered: lens.moves = true }
    }
    Column {
        id: nav
        y: page.folded ? 16 : 40; width: parent.width; spacing: 1
        AText { x: 12; visible: !page.folded; text: page.title; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; bottomPadding: 14 }
        AField { id: search; width: parent.width; iconName: "search"; placeholderText: qsTr("Search settings"); onAccepted: if (page.hits.length) page.win.showSetting(page.hits[0].file, page.hits[0].label) }
        Item { width: 1; height: 6 }
        ASelect {
            visible: page.folded && search.text === ""; width: parent.width
            value: page.current.id; options: page.groups.reduce((all, g) => all.concat(g.ids), []).map(id => ({ value: id, label: page.parts.find(p => p.id === id).name }))
            onPicked: v => page.win.tabs.set(page.tab.tabId, "url", "aether://settings/" + v)
        }
        Repeater {
            model: page.hits
            AButton { required property var modelData; width: nav.width; implicitHeight: 32; text: modelData.label.length > 28 ? modelData.label.slice(0, 27) + "…" : modelData.label; onClicked: page.win.showSetting(modelData.file, modelData.label) }
        }
        AText { visible: search.text !== "" && !page.hits.length; x: 12; text: qsTr("Nothing found"); color: Theme.textFaint }
        Repeater {
            model: search.text || page.folded ? [] : page.groups
            Column {
                id: group
                required property var modelData
                width: nav.width; spacing: 1
                SectionLabel { x: 12; height: 38; topPadding: 10; text: group.modelData.name }
                Repeater {
                    model: page.parts.filter(p => group.modelData.ids.includes(p.id)).sort((a, b) => group.modelData.ids.indexOf(a.id) - group.modelData.ids.indexOf(b.id))
                    AbstractButton {
                        id: item
                        required property var modelData
                        readonly property bool active: page.current.id === modelData.id
                        onActiveChanged: if (active) page.chosen = item
                        Component.onCompleted: if (active) page.chosen = item
                        width: nav.width; height: 36; hoverEnabled: true
                        Accessible.name: modelData.name
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        onClicked: page.win.tabs.set(page.tab.tabId, "url", "aether://settings/" + modelData.id)
                        background: Rectangle {
                            radius: Theme.radius; color: !item.active && item.hovered ? Theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: Theme.fast } }
                            AFocusRing { target: item }
                        }
                        contentItem: Item {
                            AIcon { x: 12; anchors.verticalCenter: parent.verticalCenter; name: item.modelData.icon; size: 16; color: item.active ? Theme.accentText : Theme.textMuted }
                            AText { x: 40; width: parent.width - 46; height: parent.height; text: item.modelData.name; color: item.active ? Theme.text : Theme.textMuted; font.weight: item.active ? Font.Medium : Font.Normal }
                        }
                    }
                }
            }
        }
    }
    }
    Flickable {
        id: flick
        clip: true
        x: page.folded ? 16 : navArea.x + navArea.width + (page.narrow ? 14 : 36); width: parent.width - x; y: page.folded ? navArea.height : 0; height: parent.height - y
        contentHeight: loader.y + loader.height + 40
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AScrollBar {}
        AText { x: 2; y: 40; visible: !page.folded; text: page.current.name; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; font.letterSpacing: -0.6 }
        Enter { id: sectionArrives; item: loader; rise: 14 }
        Loader { id: loader; y: page.folded ? 0 : Math.round(56 + Theme.heading * 1.43); width: Math.min(800, parent.width - (page.folded ? 16 : 28)); source: "../settings/" + page.current.file + ".qml"; onLoaded: { sectionArrives.play(); item.win = Qt.binding(() => page.win); Qt.callLater(page.reveal); } }
    }
}
