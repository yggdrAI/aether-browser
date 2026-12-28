// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// One of a few choices: options [{value, label, icon?}]
Rectangle {
    id: seg
    property var options: []
    property var value
    signal picked(var value)
    implicitHeight: Theme.control
    property real wanted: 0 // sum of what the labels ask for
    readonly property real extra: options.length ? Math.max(0, (width - 6 - wanted) / options.length) : 0
    implicitWidth: wanted + 6
    function measure() { let sum = 0; for (let i = 0; i < cells.count; ++i) sum += cells.itemAt(i)?.want ?? 0; wanted = sum; }
    radius: Theme.radius
    color: Theme.field
    border.color: Theme.line
    Row {
        id: row
        x: 3; y: 3
        Repeater {
            id: cells
            model: seg.options
            AbstractButton {
                id: cell
                required property var modelData
                readonly property bool chosen: modelData.value === seg.value
                height: seg.height - 6
                readonly property real want: Math.ceil(label.implicitWidth) + (modelData.icon ? 42 : 24)
                onWantChanged: Qt.callLater(seg.measure)
                Component.onCompleted: Qt.callLater(seg.measure)
                width: want + seg.extra
                hoverEnabled: true
                Accessible.name: modelData.label
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                onClicked: if (!chosen) seg.picked(modelData.value)
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: cell.chosen ? Theme.accentSoft : cell.hovered ? Theme.hover : "transparent"
                    border.color: cell.chosen ? Theme.accentLine : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.fast } }
                    AFocusRing { target: cell }
                }
                contentItem: Item {
                    Row {
                        anchors.centerIn: parent
                        spacing: 6
                        AIcon { visible: !!cell.modelData.icon; name: cell.modelData.icon ?? ""; size: 14; color: label.color; anchors.verticalCenter: parent.verticalCenter }
                        AText { id: label; text: cell.modelData.label; font.pixelSize: Theme.small; font.weight: Font.Medium; color: cell.chosen ? Theme.text : Theme.textMuted }
                    }
                }
            }
        }
    }
}
