// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Label and explanation on the left, one control on the right.
Item {
    id: row
    default property alias control: slot.data
    property string label
    property string note
    width: parent?.width ?? 0
    implicitHeight: Math.max(slot.childrenRect.height, texts.height) + 20
    Rectangle { visible: row.y > 4; y: -Theme.gap2 / 2 - 0.5; width: parent.width; height: 1; color: Theme.line; opacity: 0.7 }
    Rectangle { // found by the search
        anchors { fill: parent; leftMargin: -8; rightMargin: -8 } radius: Theme.radius; color: Theme.accentSoft; border.color: Theme.accentLine
        opacity: Theme.wanted !== "" && Theme.wanted === row.label ? 1 : 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.slow } }
    }
    Column {
        id: texts
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - slot.width - 24
        spacing: 2
        AText { width: parent.width; text: row.label; wrapMode: Text.Wrap }
        AText { width: parent.width; visible: text !== ""; text: row.note; color: Theme.textFaint; font.pixelSize: Theme.small; wrapMode: Text.Wrap; maximumLineCount: 6 }
    }
    Item { id: slot; anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: childrenRect.width; height: childrenRect.height }
}
