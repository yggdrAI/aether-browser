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
    property real openness: folded ? 0 : 1 // of its group
    Behavior on openness { enabled: Theme.settled; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
    width: strip ? (pinned ? 44 : stripWidth) * room : list?.width ?? 0; height: tucked ? 0 : strip ? 36 : 38 * room
    property real arrived: 1 // a new tab opens its own gap, one that goes closes it
    readonly property real room: openness * arrived
    ListView.onAdd: if (Theme.settled && Theme.moving) arrive.restart()
    NumberAnimation { id: arrive; target: row; property: "arrived"; from: 0; to: 1; duration: Theme.normal; easing.type: Theme.ease }
    visible: !tucked && room > 0
    clip: room < 1
    z: drag.active ? 2 : 0

    Rectangle {
        id: tile
        transform: Glide { item: row; across: row.strip; jumps: !drag.active && (row.list?.jumps ?? false) }
        width: row.width - (row.strip ? 4 : 0); height: row.height - (row.strip ? 0 : 2)
        radius: Theme.radius
        color: row.current ? "transparent" : hover.hovered || drag.active ? Theme.hover : "transparent"
        AGlass { anchors.fill: parent; radius: parent.radius; hovered: true; opacity: row.current ? 1 : 0; visible: opacity > 0; border.color: Theme.lineStrong; Behavior on opacity { NumberAnimation { duration: Theme.fast } } }
        Behavior on color { ColorAnimation { duration: Theme.fast } }
        Behavior on x { enabled: !drag.active; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
        Behavior on y { enabled: !drag.active; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
        opacity: row.room
        scale: drag.active ? 1.03 : 1
        Behavior on scale { NumberAnimation { duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce } }
        Rectangle {
            visible: row.group !== "" && !row.current || row.current && row.strip
            Behavior on width { enabled: row.strip; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
            width: row.strip ? (row.current ? 20 : 10) : 3; height: row.strip ? 2 : 16; radius: 2
            x: row.strip ? (parent.width - width) / 2 : 0; y: row.strip ? parent.height - height : (parent.height - height) / 2
            gradient: Gradient { GradientStop { position: 0; color: row.current ? Theme.accent : Theme.hostColor(row.group) } GradientStop { position: 1; color: row.current ? Theme.accentCool : Theme.hostColor(row.group) } }
        }
        Item {
            id: mark
            width: 18; height: 18
            x: row.compact || row.strip && row.pinned ? (tile.width - width) / 2 : 11; anchors.verticalCenter: parent.verticalCenter
            opacity: row.asleep && !row.current ? 0.5 : 1
            SiteBadge { anchors.fill: parent; visible: !row.internal && opacity > 0; opacity: row.loading ? 0 : 1; scale: row.loading ? Theme.shrunk(0.5) : 1; Behavior on opacity { NumberAnimation { duration: Theme.normal } } Behavior on scale { NumberAnimation { duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce } } icon: row.icon; host: Theme.bareHost(row.url) }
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
