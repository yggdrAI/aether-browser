// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// Drop-down: options [{value, label}]
AbstractButton {
    id: select
    property var options: []
    property var value
    signal picked(var value)
    readonly property var chosen: options.find(o => o.value === value)
    implicitHeight: Theme.control
    implicitWidth: 200
    hoverEnabled: true
    Accessible.name: label.text
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onClicked: menu.show(options.map(o => ({ text: o.label, checked: o.value === value, run: () => select.picked(o.value) })), 0, height + 4)
    background: Rectangle {
        radius: Theme.radius
        color: select.hovered ? Theme.hover : Theme.field
        border.color: menu.visible ? Theme.accentLine : Theme.line
        AFocusRing { target: select }
    }
    contentItem: Item {
        AText { id: label; anchors { fill: parent; leftMargin: 12; rightMargin: 32 } text: select.chosen?.label ?? "" }
        AIcon { name: "chevron-down"; size: 15; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } }
    }
    AMenu { id: menu; width: Math.max(select.width, 180) }
}
