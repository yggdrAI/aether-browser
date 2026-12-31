// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// One bar per day: values [{day, count}]
Item {
    id: chart
    property var values: []
    readonly property real peak: Math.max(1, ...values.map(v => v.count))
    readonly property real slot: width / Math.max(1, values.length)
    readonly property int step: Math.ceil(44 / Math.max(1, slot)) // days between two dates
    property int hovered: -1
    implicitHeight: 130
    Rectangle { width: parent.width; height: 1; y: chart.height - 18; color: Theme.line }
    Rows {
        id: bars
        rows: chart.values
        Item {
            id: cell
            required property int index
            readonly property var modelData: bars.at(index)
            readonly property bool last: index === chart.values.length - 1
            x: index * chart.slot; width: chart.slot; height: chart.height
            HoverHandler { id: hover; onHoveredChanged: hovered ? chart.hovered = cell.index : chart.hovered === cell.index ? chart.hovered = -1 : undefined }
            Rectangle {
                width: Math.min(24, parent.width - 4); anchors.horizontalCenter: parent.horizontalCenter
                height: cell.modelData.count ? Math.max(3, (chart.height - 40) * cell.modelData.count / chart.peak) : 0
                y: chart.height - 18 - height
                topLeftRadius: 4; topRightRadius: 4
                color: hover.hovered ? Qt.lighter(Theme.accent, 1.2) : Theme.accent
            }
            AText {
                visible: hover.hovered || (cell.last && cell.modelData.count > 0)
                anchors.horizontalCenter: parent.horizontalCenter
                y: chart.height - 36 - (chart.height - 40) * cell.modelData.count / chart.peak
                text: Theme.number(cell.modelData.count); font.pixelSize: Theme.tiny; color: Theme.textMuted; elide: Text.ElideNone
            }
            AText {
                visible: chart.hovered < 0 ? (chart.values.length - 1 - cell.index) % chart.step === 0 : hover.hovered
                anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
                text: Qt.formatDate(cell.modelData.day, "d MMM"); font.pixelSize: Theme.tiny; color: Theme.textFaint; elide: Text.ElideNone
            }
        }
    }
}
