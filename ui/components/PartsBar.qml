// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// A whole and its parts: [{label, value, color}], with the names below.
Column {
    id: bar
    property var parts: []
    property var format: v => v
    readonly property real sum: Math.max(1, parts.reduce((s, p) => s + p.value, 0))
    property int at: -1
    spacing: 14
    Row {
        width: parent.width; height: 14; spacing: 2
        Rows {
            id: blocks
            rows: bar.parts
            Rectangle {
                required property int index
                readonly property var modelData: blocks.at(index)
                width: Math.max(3, (bar.width - 2 * (bar.parts.length - 1)) * modelData.value / bar.sum); height: 14; radius: 4
                color: modelData.color; opacity: bar.at < 0 || bar.at === index ? 1 : 0.35
                Behavior on width { NumberAnimation { duration: Theme.slow; easing.type: Theme.ease } }
                Behavior on opacity { NumberAnimation { duration: Theme.fast } }
                HoverHandler { onHoveredChanged: bar.at = hovered ? parent.index : -1 }
            }
        }
    }
    Flow {
        width: parent.width; spacing: 22
        Rows {
            id: names
            rows: bar.parts
            Row {
                required property int index
                readonly property var modelData: names.at(index)
                spacing: 8; opacity: bar.at < 0 || bar.at === index ? 1 : 0.5
                Rectangle { width: 9; height: 9; radius: 3; color: parent.modelData.color; anchors.verticalCenter: parent.verticalCenter }
                AText { text: parent.modelData.label; font.pixelSize: Theme.small; color: Theme.textMuted }
                AText { text: bar.format(parent.modelData.value); font.pixelSize: Theme.small; font.weight: Font.Medium }
                HoverHandler { onHoveredChanged: bar.at = hovered ? parent.index : -1 }
            }
        }
    }
}
