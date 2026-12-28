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
    readonly property var hits: { const words = search.text.trim().toLowerCase().split(/\s+/).filter(Boolean); return words.length ? SettingsIndex.entries.filter(e => { const t = (e.label + " " + (parts.find(p => p.file === e.file)?.name ?? "")).toLowerCase(); return words.every(w => t.includes(w)); }).slice(0, 14) : []; }
    // Scrolls to the row that was searched for.
    function reveal() {
        const look = item => { for (const c of item.children) { if ((c.label === Theme.wanted || c.title === Theme.wanted) && c.visible) return c; const deep = look(c); if (deep) return deep; } return null; };
        const row = Theme.wanted && loader.item ? look(loader.item) : null;
        if (row) flick.contentY = Math.max(0, Math.min(flick.contentHeight - flick.height, row.mapToItem(flick.contentItem, 0, 0).y - 120));
        if (Theme.wanted) dim.restart();
    }
    Timer { id: dim; interval: 2600; onTriggered: Theme.wanted = "" }
    Connections { target: Theme; function onWantedChanged() { Qt.callLater(page.reveal); } }
    readonly property var groups: [{ name: qsTr("Look and use"), ids: ["appearance", "general", "search", "workspaces", "sessions", "shortcuts"] }, { name: qsTr("Privacy and security"), ids: ["privacy", "shield", "scripts", "passwords"] },
        { name: qsTr("System"), ids: ["performance", "downloads", "extensions", "assistant", "advanced", "about"] }]
    readonly property bool narrow: width < 720
    color: Theme.page
    Glow { x: (parent.width - width) / 2; y: -height * 0.62; width: Math.max(900, parent.width * 0.9); height: 620; opacity: 0.55 }
    Image { anchors.fill: parent; visible: !Theme.strong; source: "qrc:/grain.png"; fillMode: Image.Tile; opacity: Theme.dark ? 0.4 : 0.25 }

    Flickable {
        id: navArea
        x: 20; width: page.narrow ? 170 : 220; height: parent.height; contentHeight: nav.height + 60; clip: true; boundsBehavior: Flickable.StopAtBounds
    Column {
        id: nav
        y: 40; width: parent.width; spacing: 1
        AText { x: 12; text: page.title; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; bottomPadding: 14 }
        AField { id: search; width: parent.width; iconName: "search"; placeholderText: qsTr("Search settings"); onAccepted: if (page.hits.length) page.win.showSetting(page.hits[0].file, page.hits[0].label) }
        Item { width: 1; height: 6 }
        Repeater {
            model: page.hits
            AButton { required property var modelData; width: nav.width; implicitHeight: 32; text: modelData.label.length > 28 ? modelData.label.slice(0, 27) + "…" : modelData.label; onClicked: page.win.showSetting(modelData.file, modelData.label) }
        }
        AText { visible: search.text !== "" && !page.hits.length; x: 12; text: qsTr("Nothing found"); color: Theme.textFaint }
        Repeater {
            model: search.text ? [] : page.groups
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
                        width: nav.width; height: 36; hoverEnabled: true
                        Accessible.name: modelData.name
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        onClicked: page.win.tabs.set(page.tab.tabId, "url", "aether://settings/" + modelData.id)
                        background: Rectangle {
                            radius: Theme.radius; color: !item.active && item.hovered ? Theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: Theme.fast } }
                            AGlass { visible: item.active; anchors.fill: parent; radius: parent.radius; hovered: true }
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
        anchors { left: navArea.right; leftMargin: page.narrow ? 14 : 36; right: parent.right; top: parent.top; bottom: parent.bottom }
        contentHeight: loader.y + loader.height + 40
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AScrollBar {}
        AText { x: 2; y: 40; text: page.current.name; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; font.letterSpacing: -0.6 }
        Loader { id: loader; y: 96; width: Math.min(800, parent.width - 28); source: "../settings/" + page.current.file + ".qml"; onLoaded: { item.win = Qt.binding(() => page.win); Qt.callLater(page.reveal); } }
    }
}
