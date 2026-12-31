// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Label and explanation on the left, one control on the right, or below where
// the row is too short for both. Give controls an implicitWidth, not a width,
// so that they can shrink.
Item {
    id: row
    default property alias control: slot.data
    property string label
    property string note
    readonly property Item main: slot.children[0] ?? null
    property real natural: main?.visible ? main.implicitWidth || main.width : 0 // what the control asks for
    readonly property bool stacked: natural > 60 && width - natural < 190
    width: parent?.width ?? 0
    implicitHeight: (stacked ? texts.height + 10 + slot.childrenRect.height : Math.max(slot.childrenRect.height, texts.height)) + 20
    Binding { target: row.main; property: "width"; value: row.width; when: row.stacked && row.natural > row.width }
    Rectangle { visible: row.y > 4; y: -Theme.gap2 / 2 - 0.5; width: parent.width; height: 1; color: Theme.line; opacity: 0.7 }
    Rectangle { // found by the search
        anchors { fill: parent; leftMargin: -8; rightMargin: -8 } radius: Theme.radius; color: Theme.accentSoft; border.color: Theme.accentLine
        opacity: Theme.wanted !== "" && Theme.wanted === row.label ? 1 : 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.slow } }
    }
    Column {
        id: texts
        y: row.stacked ? 10 : (parent.height - height) / 2
        width: row.stacked ? parent.width : parent.width - slot.width - 24
        spacing: 2
        AText { width: parent.width; text: row.label; wrapMode: Text.Wrap }
        AText { width: parent.width; visible: text !== ""; text: row.note; color: Theme.textFaint; font.pixelSize: Theme.small; wrapMode: Text.Wrap; maximumLineCount: 6 }
    }
    Item { id: slot; x: row.stacked ? 0 : parent.width - width; y: row.stacked ? texts.y + texts.height + 10 : (parent.height - height) / 2; width: childrenRect.width; height: childrenRect.height }
}
