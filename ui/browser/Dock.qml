// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// A second place beside the page: control over the computer's load, the sound and
// picture of the tabs, and web apps that stay open.
AGlass {
    id: dock
    required property var win
    readonly property string kind: win.dockShown          // control | media | web:<address>
    readonly property var apps: Array.from(Prefs.webPanels)
    radius: Theme.radiusSheet
    Row {
        id: ways
        x: 8; y: 8; spacing: 2
        width: parent.width - 52; clip: true
        IconButton { iconName: "cpu"; tip: qsTr("Control"); active: dock.kind === "control"; onClicked: dock.win.dock = "control" }
        IconButton { iconName: "music"; tip: qsTr("Media"); active: dock.kind === "media"; onClicked: dock.win.dock = "media" }
        Repeater {
            model: dock.apps
            AbstractButton {
                id: app
                required property var modelData
                readonly property bool on: dock.kind === "web:" + modelData.url
                width: 32; height: 32; hoverEnabled: true; Accessible.name: modelData.name
                onClicked: dock.win.dock = "web:" + modelData.url
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                background: Rectangle { radius: Theme.radiusSmall; color: app.on ? Theme.accentSoft : app.hovered ? Theme.hover : "transparent"; AFocusRing { target: app } }
                contentItem: Item { SiteBadge { size: 18; host: Theme.bareHost(app.modelData.url); anchors.centerIn: parent } }
                ATooltip { visible: app.hovered; text: app.modelData.name }
            }
        }
        IconButton { iconName: "plus"; tip: qsTr("Add a web app"); active: dock.kind === "add"; onClicked: dock.win.dock = "add" }
    }
    IconButton { anchors { right: parent.right; rightMargin: 8 } y: 8; iconName: "x"; tip: qsTr("Close"); onClicked: dock.win.dock = "" }
    Rectangle { y: 47; width: parent.width; height: 1; color: Theme.line }
    Item {
        id: room
        anchors { fill: parent; topMargin: 48 }
        Loader { anchors { fill: parent; margins: 16 } active: dock.kind === "control" && dock.visible; sourceComponent: ControlPanel { win: dock.win } }
        Loader { anchors { fill: parent; margins: 16 } active: dock.kind === "media" && dock.visible; sourceComponent: MediaPanel { win: dock.win } }
        Loader { anchors { fill: parent; margins: 16 } active: dock.kind === "add"; sourceComponent: AddPanel { win: dock.win } }
        Repeater { // these stay alive once they were opened, so messages keep coming
            model: dock.apps
            Loader {
                id: slot
                required property var modelData
                readonly property bool on: dock.kind === "web:" + modelData.url
                anchors { fill: parent; margins: 6 }
                active: false; visible: on
                onOnChanged: if (on) active = true
                Component.onCompleted: if (on) active = true
                sourceComponent: WebPanel { win: dock.win; address: slot.modelData.url }
            }
        }
    }
}
