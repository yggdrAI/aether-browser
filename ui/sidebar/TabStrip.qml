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
    height: 42
    ListView {
        id: list
        x: 6; y: 6; height: 34
        width: Math.min(contentWidth, strip.width - 56)
        orientation: ListView.Horizontal
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width
        model: WorkspaceTabs { sourceModel: strip.win.tabs; workspace: strip.win.tabs.workspace }
        readonly property real share: Math.max(110, Math.min(230, (strip.width - 60) / Math.max(1, count)))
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
    IconButton { x: list.x + list.width + 6; y: 7; iconName: "plus"; tip: qsTr("New tab"); onClicked: strip.win.newTab() }
    DragHandler { target: null; onActiveChanged: if (active) strip.win.startSystemMove() }
    z: -1
}
