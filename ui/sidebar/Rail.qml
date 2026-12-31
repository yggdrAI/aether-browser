// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// The sidebar when the tabs are on top: a column of icons, and one panel that opens beside it.
Item {
    id: rail
    required property var win
    readonly property bool compact: true
    readonly property bool gone: Prefs.sidebarCollapsed
    readonly property bool mirrored: Prefs.sidebarSide === "right"
    property string panel: ""                // "" is closed
    readonly property bool open: panel !== "" && panel !== "tabs" && !gone
    readonly property int slim: 52
    readonly property int panelWidth: Math.min(Prefs.sidebarWidth + 20, win.width * 0.45)
    readonly property var panels: [{ id: "bookmarks", icon: "bookmark", name: qsTr("Bookmarks") }, { id: "reading", icon: "book-open", name: qsTr("Reading list") },
        { id: "history", icon: "history", name: qsTr("History") }, { id: "downloads", icon: "download", name: qsTr("Downloads") }]
    readonly property real wanted: gone ? 8 : slim + (open ? panelWidth + 8 : 0)
    readonly property bool resizing: grip.active
    property string last: "bookmarks"        // still on show while it slides away
    onPanelChanged: { if (panel !== "") { last = panel; } }
    width: wanted
    Behavior on width { enabled: !grip.active; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }

    Item {
        id: column
        visible: !rail.gone
        x: rail.mirrored ? rail.width - width : 0
        width: rail.slim; height: parent.height
        AbstractButton {
            id: head
            x: (parent.width - width) / 2; y: 4; width: 38; height: 38; hoverEnabled: true
            Accessible.name: qsTr("Workspace: %1").arg(rail.win.space.name)
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            onClicked: if (!rail.win.isPrivate) rail.win.showSpaceMenu(head)
            background: Item { AFocusRing { target: head } }
            contentItem: Item {
                Rectangle {
                    anchors.centerIn: parent; width: 30; height: 30; radius: Theme.radius - 1
                    gradient: Gradient { GradientStop { position: 0; color: Qt.lighter(Theme.accent, head.hovered ? 1.35 : 1.22) } GradientStop { position: 1; color: Qt.darker(Theme.accentCool, 1.12) } }
                    AIcon { anchors.centerIn: parent; size: 15; color: Theme.accentInk; name: rail.win.isPrivate ? "venetian-mask" : rail.win.space.icon ?? "globe" }
                }
            }
            ATooltip { visible: head.hovered; text: rail.win.isPrivate ? qsTr("Private window") : qsTr("Workspace: %1").arg(rail.win.space.name) }
        }
        Column {
            id: ways
            anchors { top: head.bottom; topMargin: 8; horizontalCenter: parent.horizontalCenter } spacing: 4
            Repeater {
                model: rail.panels
                IconButton {
                    required property var modelData
                    width: 38; height: 36; iconSize: 18; iconName: modelData.icon; tip: modelData.name; active: rail.panel === modelData.id
                    onClicked: rail.panel = active ? "" : modelData.id
                    Rectangle { // running downloads
                        visible: parent.modelData.id === "downloads" && Downloads.active > 0
                        height: 3; radius: 2; color: Theme.accent; anchors { bottom: parent.bottom; left: parent.left; margins: 4 }
                        width: (parent.width - 8) * Math.max(0.1, Downloads.progress)
                    }
                }
            }
        }
        Column { // the dock on the other side of the page
            id: more
            anchors { top: ways.bottom; topMargin: 4; horizontalCenter: parent.horizontalCenter } spacing: 4
            Rectangle { width: 22; height: 1; color: Theme.lineStrong; anchors.horizontalCenter: parent.horizontalCenter }
            IconButton { width: 38; height: 36; iconSize: 18; iconName: "cpu"; tip: qsTr("Control"); active: rail.win.dock === "control"; onClicked: rail.win.commands.control() }
            Repeater {
                model: Array.from(Prefs.webPanels).slice(0, Math.max(0, Math.floor((column.height - ways.y - ways.height - 120) / 40)))
                AbstractButton {
                    id: app
                    required property var modelData
                    readonly property string kind: "web:" + modelData.url
                    width: 38; height: 36; hoverEnabled: true; Accessible.name: modelData.name
                    onClicked: rail.win.dock = rail.win.dock === kind ? "" : kind
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: Theme.radiusSmall; color: rail.win.dock === app.kind ? Theme.accentSoft : app.hovered ? Theme.hover : "transparent"; AFocusRing { target: app } }
                    contentItem: Item { SiteBadge { size: 20; host: Theme.bareHost(app.modelData.url); anchors.centerIn: parent } }
                    ATooltip { visible: app.hovered; text: app.modelData.name }
                }
            }
            IconButton { width: 38; height: 32; iconSize: 15; iconName: "plus"; tip: qsTr("Add a web app"); active: rail.win.dock === "add"; onClicked: rail.win.dock = active ? "" : "add" }
        }
        Column {
            anchors { bottom: parent.bottom; bottomMargin: 10; horizontalCenter: parent.horizontalCenter } spacing: 4
            // In a low window the panels come first.
            readonly property int room: Math.max(0, Math.floor((column.height - more.y - more.height - 30) / 40))
            Repeater {
                model: Prefs.sidebarItems.filter(i => !rail.panels.some(p => p.id === i)).slice(-parent.room || Infinity)
                IconButton {
                    required property string modelData
                    width: 38; height: 36; iconSize: 18; iconName: rail.win.icons[modelData] ?? "command"; tip: rail.win.labelOf(modelData)
                    active: rail.win.isOn(modelData); onClicked: rail.win.commands[modelData]?.()
                }
            }
        }
    }
    Item { // the panel comes out from behind the column, and is not seen through it
        x: rail.mirrored ? 0 : rail.slim; width: Math.max(0, rail.width - rail.slim); height: parent.height
        clip: rail.width !== rail.wanted
        Loader {
            id: box
            active: rail.open || rail.width > rail.slim + 9; visible: active
            x: rail.mirrored ? 0 : parent.width - width - 8; width: rail.panelWidth; height: parent.height - 8
            opacity: rail.open ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Theme.normal } }
            sourceComponent: AGlass {
                radius: Theme.radiusSheet
                SidePanel { anchors { fill: parent; margins: 12 } win: rail.win; kind: rail.last; label: rail.panels.find(p => p.id === rail.last)?.name ?? ""; closable: true; onClosed: rail.panel = "" }
            }
        }
    }
    Item { // resize
        visible: rail.open && !rail.win.cramped
        x: rail.mirrored ? -4 : rail.width - 5; width: 8; height: parent.height
        HoverHandler { id: edge; cursorShape: Qt.SplitHCursor }
        Rectangle { anchors.centerIn: parent; width: 3; height: 44; radius: 2; color: Theme.accent; opacity: edge.hovered || grip.active ? 0.8 : 0; Behavior on opacity { NumberAnimation { duration: Theme.normal } } }
        DragHandler {
            id: grip
            target: null
            property real from
            onActiveChanged: if (active) from = Prefs.sidebarWidth
            onTranslationChanged: if (active) Prefs.set("sidebarWidth", Math.round(Math.max(224, Math.min(420, from + translation.x * (rail.mirrored ? -1 : 1)))))
        }
    }
}
