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
        width: Math.min(contentWidth, strip.width - x - 50 - strip.keep)
        orientation: ListView.Horizontal
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width
        model: WorkspaceTabs { sourceModel: strip.win.tabs; workspace: strip.win.tabs.workspace }
        readonly property real share: Math.max(110, Math.min(230, (strip.width - 70 - strip.keep) / Math.max(1, count)))
        delegate: TabRow { win: strip.win; strip: true; stripWidth: list.share }
        section.property: "group"
        section.delegate: GroupHead { win: strip.win; strip: true }
        moveDisplaced: Transition { NumberAnimation { property: "x"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        displaced: Transition { NumberAnimation { property: "x"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        WheelHandler { acceptedDevices: PointerDevice.Mouse; onWheel: e => list.contentX = Math.max(0, Math.min(list.contentWidth - list.width, list.contentX - e.angleDelta.y)) }
        Connections {
            target: strip.win.tabs
            function onCurrentChanged() {
                const i = strip.win.tabs.idsIn(strip.win.tabs.workspace).indexOf(strip.win.tabs.current);
                if (i >= 0) Qt.callLater(() => list.positionViewAtIndex(i, ListView.Contain));
            }
        }
    }
    IconButton { x: list.x + list.width + 6; y: 9; iconName: "plus"; tip: qsTr("New tab"); onClicked: strip.win.newTab() }
    DragHandler { target: null; onActiveChanged: if (active) strip.win.startSystemMove() }
    HoverHandler { onHoveredChanged: if (hovered) strip.win.currentTab?.snap() }
    TapHandler { onDoubleTapped: strip.win.toggleMaximized() }
    z: -1
}
