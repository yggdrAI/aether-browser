// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

Item {
    id: row
    required property var win
    required property int index
    required property int tabId
    required property url url
    required property string title
    required property url icon
    required property bool pinned
    required property bool protectedTab
    required property bool loading
    required property bool audible
    required property bool muted
    required property string state
    required property string group
    property bool strip: false       // in a row above the toolbar
    property real stripWidth: 200
    readonly property bool folded: group !== "" && !current && win.isFolded(group)
    property bool compact: false
    readonly property bool current: tabId === win.currentId
    readonly property bool internal: String(url).startsWith("aether:")
    readonly property bool asleep: state === "discarded" || state === "unloaded"
    readonly property string name: title || (internal ? qsTr("New tab") : Theme.bareHost(url)) || qsTr("New tab")
    property ListView list: ListView.view

    // In the sidebar a pinned tab is a tile above the list; it keeps its place here.
    readonly property bool tucked: pinned && !strip
    width: strip ? (folded ? 0 : pinned ? 44 : stripWidth) : list?.width ?? 0; height: folded || tucked ? 0 : strip ? 36 : 38
    visible: !folded && !tucked
    z: drag.active ? 2 : 0

    Rectangle {
        id: tile
        width: row.width - (row.strip ? 4 : 0); height: row.height - (row.strip ? 0 : 2)
        radius: Theme.radius
        color: row.current ? "transparent" : hover.hovered || drag.active ? Theme.hover : "transparent"
        AGlass { anchors.fill: parent; radius: parent.radius; hovered: true; visible: row.current; border.color: Theme.lineStrong }
        Behavior on color { ColorAnimation { duration: Theme.fast } }
        Behavior on x { enabled: !drag.active; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
        Behavior on y { enabled: !drag.active; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
        scale: drag.active ? 1.02 : 1
        Rectangle {
            visible: row.group !== "" && !row.current || row.current && row.strip
            width: row.strip ? 20 : 3; height: row.strip ? 2 : 16; radius: 2
            x: row.strip ? (parent.width - width) / 2 : 0; y: row.strip ? parent.height - height : (parent.height - height) / 2
            gradient: Gradient { GradientStop { position: 0; color: row.current ? Theme.accent : Theme.hostColor(row.group) } GradientStop { position: 1; color: row.current ? Theme.accentCool : Theme.hostColor(row.group) } }
        }
        Item {
            id: mark
            width: 18; height: 18
            x: row.compact || row.strip && row.pinned ? (tile.width - width) / 2 : 11; anchors.verticalCenter: parent.verticalCenter
            opacity: row.asleep && !row.current ? 0.5 : 1
            SiteBadge { anchors.fill: parent; visible: !row.internal && !row.loading; icon: row.icon; host: Theme.bareHost(row.url) }
            AIcon {
                anchors.centerIn: parent; visible: row.internal; size: 16; color: row.current ? Theme.accentText : Theme.textMuted
                name: ({ history: "history", bookmarks: "bookmark", downloads: "download", reading: "book-open", shield: "shield", performance: "gauge", settings: "settings" })[String(row.url).replace(/^aether:\/*/, "").replace(/[/?#].*$/, "")] ?? "layout-grid"
            }
            Rectangle {
                id: spinner
                anchors.centerIn: parent; visible: row.loading && !row.internal
                width: 15; height: 15; radius: 8; color: "transparent"; border { width: 2; color: Theme.accentSoft }
                Rectangle { width: 5; height: 5; radius: 3; x: 5; y: -1; color: Theme.accent }
                RotationAnimator on rotation { running: spinner.visible && Theme.moving; from: 0; to: 360; duration: 900; loops: Animation.Infinite }
            }
        }
        AText {
            visible: !row.compact && !(row.strip && row.pinned)
            anchors { left: mark.right; leftMargin: 10; right: extras.left; rightMargin: 4; verticalCenter: parent.verticalCenter }
            text: row.name
            color: row.current ? Theme.text : Theme.textMuted; font.weight: row.current ? Font.Medium : Font.Normal
            opacity: row.asleep && !row.current ? 0.75 : 1
        }
        Row {
            id: extras
            visible: !row.compact && !(row.strip && row.pinned)
            anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter }
            spacing: 1
            IconButton {
                visible: row.audible || row.muted
                width: 24; height: 24; iconSize: 14; iconName: row.muted ? "volume-x" : "volume-2"
                tip: row.muted ? qsTr("Unmute") : qsTr("Mute"); onClicked: row.win.tabs.set(row.tabId, "muted", !row.muted)
            }
            AIcon { visible: row.protectedTab && !hover.hovered; name: "coffee"; size: 13; color: Theme.textFaint; anchors.verticalCenter: parent.verticalCenter }
            AIcon { visible: (row.state === "discarded" || row.state === "frozen") && !hover.hovered && !row.current; name: "moon"; size: 13; color: Theme.textFaint; anchors.verticalCenter: parent.verticalCenter }
            AIcon { visible: row.pinned && !hover.hovered; name: "pin"; size: 13; color: Theme.textFaint; anchors.verticalCenter: parent.verticalCenter }
            IconButton { visible: hover.hovered && !row.pinned; width: 24; height: 24; iconSize: 14; iconName: "x"; tip: qsTr("Close tab"); onClicked: row.win.closeTab(row.tabId) }
            Item { width: 4; height: 1 }
        }
    }
    HoverHandler { id: hover; onHoveredChanged: row.win.peek(hovered && !drag.active ? row : null) }
    TapHandler { onPressedChanged: if (pressed) row.win.tabs.setCurrent(row.tabId) }
    TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: row.win.closeTab(row.tabId) }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: point => row.win.showTabMenu(row, point.position) }
    DragHandler {
        id: drag
        target: tile
        xAxis.enabled: row.strip
        yAxis.enabled: !row.strip
        onActiveChanged: if (!active) { tile.x = 0; tile.y = 0; row.win.tabs.settleGroup(row.tabId); }
        onTranslationChanged: {
            const at = row.list.indexAt(row.strip ? row.x + tile.x + row.width / 2 : 10, row.strip ? 10 : row.y + tile.y + row.height / 2);
            if (active && at !== row.index && at >= 0) row.win.tabs.move(row.tabId, at);
        }
    }
}
