// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

Rectangle {
    id: tile
    property string label
    property string value
    property string note
    property string iconName
    implicitHeight: 96
    radius: Theme.radiusLarge
    color: Theme.card
    border.color: Theme.line
    AIcon { name: tile.iconName; size: 16; color: Theme.accentText; anchors { right: parent.right; top: parent.top; margins: 14 } }
    Column {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.gap4 }
        spacing: 3
        AText { width: parent.width - 20; text: tile.label; color: Theme.textMuted; font.pixelSize: Theme.small }
        AText { width: parent.width; text: tile.value; font.pixelSize: 24; font.weight: Font.DemiBold }
        AText { width: parent.width; text: tile.note; color: Theme.textFaint; font.pixelSize: Theme.tiny; visible: text !== "" }
    }
}
