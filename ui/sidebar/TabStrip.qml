// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

// The tabs of the workspace in a row above the toolbar.
Item {
    id: strip
    required property var win
    property real room: 10 // left free at either side, for window controls
    property real keep: 0
    height: 46
    ListView {
        id: list
        x: strip.room; y: 7; height: 36
        width: strip.width - x - 92 - strip.keep // all the room; what is free still moves the window
        orientation: ListView.Horizontal
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width
        model: WorkspaceTabs { sourceModel: strip.win.tabs; workspace: strip.win.tabs.workspace }
        // Tabs make room when one comes or goes, but follow the window at once.
        property real share: 0
        property real seenWidth: -1
        property bool glides: false
        onFitChanged: { glides = Theme.settled && seenWidth === strip.width; seenWidth = strip.width; share = fit; }
        Behavior on share { enabled: list.glides; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
        ScrollTo { id: scroll; list: list }
        readonly property real fit: Math.max(110, Math.min(Prefs.tabWidth, (strip.width - 112 - strip.keep) / Math.max(1, count)))
        delegate: TabRow { win: strip.win; strip: true; stripWidth: list.share }
        section.property: "group"
        section.delegate: GroupHead { win: strip.win; strip: true }
        remove: Transition { NumberAnimation { property: "arrived"; to: 0; duration: Theme.normal; easing.type: Theme.ease } }
        property bool jumps: false // see Glide
        function jump() { jumps = true; calm.restart(); }
        Timer { id: calm; interval: 50; onTriggered: list.jumps = false }
        Connections {
            target: list.model
            function onRowsAboutToBeRemoved() { list.jump(); }
            function onRowsAboutToBeMoved() { list.jump(); }
            function onLayoutAboutToBeChanged() { list.jump(); }
        }
        WheelHandler { acceptedDevices: PointerDevice.Mouse; onWheel: e => list.contentX = Math.max(0, Math.min(list.contentWidth - list.width, list.contentX - e.angleDelta.y)) }
        Connections {
            target: strip.win.tabs
            function onCurrentChanged() {
                const i = strip.win.tabs.idsIn(strip.win.tabs.workspace).indexOf(strip.win.tabs.current);
                if (i >= 0) Qt.callLater(() => scroll?.go(i));
            }
        }
    }
    IconButton { id: plus; x: list.x + Math.min(list.contentWidth, list.width) + 6; y: 9; iconName: "plus"; transform: Glide { item: plus; across: true; jumps: list.jumps }
        tip: qsTr("New tab"); onClicked: strip.win.newTab() }
    IconButton { id: seek; x: strip.width - strip.keep - width - 10; y: 9; iconName: "chevron-down"; tip: qsTr("Search the open tabs") + "  " + Shortcuts.sequence("searchTabs"); onClicked: strip.win.commands.searchTabs() }
    DragHandler { target: null; onActiveChanged: if (active) strip.win.startSystemMove() }
    HoverHandler { onHoveredChanged: if (hovered) strip.win.currentTab?.snap() }
    TapHandler { onDoubleTapped: strip.win.toggleMaximized() }
    z: -1
}
