// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Effects
import Aether.UI

// A small picture of a tab while the pointer rests on it. The picture was
// taken when the page was last on show and never leaves the memory.
Item {
    id: peek
    required property var win
    property var row: null                // the tab row or tile it belongs to
    property bool open: false
    readonly property var picture: row ? win.thumbs[row.tabId] ?? null : null
    readonly property bool above: win.stripHeight > 0
    width: 288; height: (picture ? 180 : 0) + 58
    function place() {
        if (!row) return;
        const p = row.mapToItem(parent, 0, 0);
        x = above ? Math.max(8, Math.min(parent.width - width - 8, p.x)) : p.x + row.width + 14;
        y = above ? p.y + row.height + 10 : Math.max(8, Math.min(parent.height - height - 8, p.y - 6));
    }
    function show(item) {
        if (!item) { wait.stop(); open = false; row = null; return; }
        row = item;
        if (open) place(); else wait.restart();
    }
    Timer { id: wait; interval: 520; onTriggered: { peek.place(); peek.open = !!peek.row; } }
    onHeightChanged: if (open) place()
    visible: opacity > 0; opacity: open ? 1 : 0; scale: open ? 1 : Theme.shrunk(0.95); z: 50
    transformOrigin: above ? Item.Top : Item.Left
    // From tab to tab it glides; at first it is simply there.
    Behavior on x { enabled: peek.open; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
    Behavior on y { enabled: peek.open; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
    Behavior on opacity { NumberAnimation { duration: Theme.fast } }
    Behavior on scale { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
    RectangularShadow { anchors.fill: card; radius: card.radius; blur: 40; offset.y: 14; color: Theme.shadow }
    Rectangle {
        id: card
        anchors.fill: parent; radius: Theme.radius + 5; color: Theme.raised; border.color: Theme.lineStrong
        Image { visible: !!peek.picture; x: 6; y: 6; width: parent.width - 12; height: 170; source: peek.picture?.url ?? ""; fillMode: Image.PreserveAspectCrop; verticalAlignment: Image.AlignTop; clip: true }
        PageCorners { visible: !!peek.picture; x: 6; y: 6; width: parent.width - 12; height: 170; radius: Theme.radius; color: Theme.raised }
        Column {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 } spacing: 2
            AText { width: parent.width; text: peek.row?.name ?? ""; font.weight: Font.Medium }
            AText {
                width: parent.width; font.pixelSize: Theme.small; color: Theme.textFaint
                text: !peek.row ? "" : [peek.row.internal ? "AETHER" : Theme.bareHost(peek.row.url), peek.row.asleep ? qsTr("asleep") : "", peek.row.audible ? qsTr("playing sound") : ""].filter(Boolean).join("  ·  ")
            }
        }
    }
}
