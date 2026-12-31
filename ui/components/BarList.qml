// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Named amounts as bars of one colour: rows [{label, value}]
Column {
    id: list
    property var rows: []
    property int labelWidth: 150
    readonly property real peak: Math.max(1, ...rows.map(r => r.value))
    spacing: 6
    Rows {
        id: bars
        rows: list.rows
        Item {
            id: row
            required property int index
            readonly property var modelData: bars.at(index)
            width: list.width; height: 22
            AText { width: list.labelWidth - 10; height: parent.height; text: row.modelData.label; font.pixelSize: Theme.small; color: Theme.textMuted; elide: Text.ElideMiddle }
            Rectangle {
                x: list.labelWidth; height: 10; anchors.verticalCenter: parent.verticalCenter
                width: row.modelData.value ? Math.max(3, (parent.width - list.labelWidth - 64) * row.modelData.value / list.peak) : 0
                topRightRadius: 4; bottomRightRadius: 4
                color: Theme.accent
                AText { anchors { left: parent.right; leftMargin: 8; verticalCenter: parent.verticalCenter } text: Theme.number(row.modelData.value); font.pixelSize: Theme.small; elide: Text.ElideNone }
            }
        }
    }
}
