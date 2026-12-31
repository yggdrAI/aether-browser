// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// One of a few choices: options [{value, label, icon?}]. Where it gets less
// width than it asks for, only the chosen one keeps its label.
Rectangle {
    id: seg
    property var options: []
    property var value
    signal picked(var value)
    implicitHeight: Theme.control
    property real wanted: 0 // sum of what the labels ask for
    readonly property real extra: options.length ? Math.max(0, (width - 6 - wanted) / options.length) : 0
    implicitWidth: wanted + 6
    readonly property bool tight: wanted > 0 && width < wanted + 5
    property real least: 0 // the same with icons only
    readonly property real squeeze: tight && least > 0 ? Math.min(1, (width - 6) / least) : 1
    function measure() {
        let sum = 0, small = 0;
        for (let i = 0; i < cells.count; ++i) { const c = cells.itemAt(i); sum += c?.want ?? 0; small += c?.need ?? 0; }
        wanted = sum; least = small;
    }
    radius: Theme.radius
    color: Theme.field
    border.color: Theme.line
    Rectangle { // the chosen one lies on this; it slides to the next
        id: pill
        readonly property int index: seg.options.findIndex(o => o.value === seg.value)
        readonly property Item cell: cells.count > index && index >= 0 ? cells.itemAt(index) : null
        property bool moves: false
        property bool made: false
        Component.onCompleted: made = true
        onIndexChanged: { moves = made && Theme.settled && visible; rest.restart(); } // a new width of the control does not count
        Timer { id: rest; interval: Theme.normal + 20; onTriggered: pill.moves = false }
        visible: cell !== null
        x: 3 + (cell?.x ?? 0); y: 3; width: cell?.width ?? 0; height: seg.height - 6
        radius: Theme.radiusSmall; color: Theme.accentSoft; border.color: Theme.accentLine
        Behavior on x { enabled: pill.moves; NumberAnimation { duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce } }
        Behavior on width { enabled: pill.moves; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
    }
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
                readonly property real need: modelData.icon && !chosen ? 34 : want
                readonly property bool bare: seg.tight && !!modelData.icon && !chosen
                onWantChanged: Qt.callLater(seg.measure)
                onNeedChanged: Qt.callLater(seg.measure)
                Component.onCompleted: Qt.callLater(seg.measure)
                width: seg.tight ? Math.floor(need * seg.squeeze + Math.max(0, (seg.width - 6 - seg.least) / seg.options.length)) : want + seg.extra
                hoverEnabled: true
                text: modelData.label
                Accessible.name: text
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                onClicked: if (!chosen) seg.picked(modelData.value)
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: !cell.chosen && cell.hovered ? Theme.hover : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.fast } }
                    AFocusRing { target: cell }
                }
                contentItem: Item {
                    Row {
                        anchors.centerIn: parent
                        spacing: 6
                        AIcon { visible: !!cell.modelData.icon; name: cell.modelData.icon ?? ""; size: 14; color: label.color; anchors.verticalCenter: parent.verticalCenter }
                        AText { id: label; visible: !cell.bare; width: seg.tight ? Math.min(implicitWidth, cell.width - (cell.modelData.icon ? 32 : 10)) : implicitWidth; text: cell.modelData.label; font.pixelSize: Theme.small; font.weight: Font.Medium; color: cell.chosen ? Theme.text : Theme.textMuted }
                    }
                }
                ATooltip { visible: cell.bare && cell.hovered; text: cell.modelData.label }
            }
        }
    }
}
