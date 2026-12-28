// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Controls.Basic
import Aether.UI

AbstractButton {
    id: head
    property bool open: false
    height: 28
    Accessible.name: text
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: AFocusRing { target: head }
    contentItem: Item {
        AText { height: parent.height; text: head.text; font.weight: Font.DemiBold; font.pixelSize: Theme.title - 1 }
        AIcon { anchors { right: parent.right; verticalCenter: parent.verticalCenter } name: "chevron-down"; size: 16; rotation: head.open ? 180 : 0; Behavior on rotation { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } } }
    }
}
