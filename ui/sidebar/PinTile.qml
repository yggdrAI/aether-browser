// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

// A pinned tab: only its icon, always in the same place.
AGlass {
    id: tile
    required property var win
    required property int tabId
    required property url url
    required property string title
    required property url icon
    required property bool pinned
    required property bool loading
    required property bool audible
    required property bool muted
    required property bool protectedTab
    required property string state
    required property string group
    readonly property bool current: tabId === win.currentId
    readonly property bool internal: String(url).startsWith("aether:")
    readonly property bool asleep: state === "discarded" || state === "unloaded"
    readonly property string name: title || Theme.bareHost(url) || qsTr("New tab")
    visible: pinned
    radius: Theme.radius
    hovered: over.hovered || current
    border.color: current ? Theme.accentLine : hovered ? Theme.lineStrong : Theme.line
    scale: press.pressed ? 0.96 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fast; easing.type: Theme.ease } }
    Accessible.role: Accessible.PageTab
    Accessible.name: name
    Rectangle { opacity: tile.current ? 1 : 0; visible: opacity > 0; anchors.fill: parent; radius: parent.radius; color: Theme.accentSoft; Behavior on opacity { NumberAnimation { duration: Theme.normal } } }
    SiteBadge { anchors.centerIn: parent; visible: !tile.internal; size: 20; icon: tile.icon; host: Theme.bareHost(tile.url); opacity: tile.asleep ? 0.55 : tile.loading ? 0.7 : 1 }
    AIcon { anchors.centerIn: parent; visible: tile.internal; size: 18; name: "layout-grid" }
    AIcon { visible: tile.audible || tile.muted; name: tile.muted ? "volume-x" : "volume-2"; size: 11; anchors { right: parent.right; top: parent.top; margins: 4 } }
    HoverHandler { id: over; cursorShape: Qt.PointingHandCursor; onHoveredChanged: tile.win.peek(hovered ? tile : null) }
    TapHandler { id: press; onTapped: tile.win.tabs.setCurrent(tile.tabId) }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => tile.win.showTabMenu(tile, p.position) }
}
