// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// kind: "plain", "primary" or "danger"
AbstractButton {
    id: button
    property string kind: "plain"
    property string iconName
    readonly property color ink: kind === "primary" ? Theme.accentInk : kind === "danger" ? Theme.bad : Theme.text
    implicitHeight: Theme.control
    implicitWidth: row.implicitWidth + 28
    hoverEnabled: true
    opacity: enabled ? 1 : 0.4
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    scale: down ? 0.98 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fast; easing.type: Theme.ease } }
    background: Rectangle {
        radius: Theme.radius
        color: button.kind === "primary" ? (button.down ? Qt.darker(Theme.accent, 1.15) : button.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent)
             : button.down ? Theme.pressed : button.hovered ? Theme.hover : Theme.field
        border.width: button.kind === "primary" ? 0 : 1
        border.color: button.kind === "danger" ? Qt.alpha(Theme.bad, 0.35) : Theme.line
        Behavior on color { ColorAnimation { duration: Theme.fast } }
        Rectangle { // light on the upper half of the main button
            visible: button.kind === "primary"; anchors.fill: parent; radius: parent.radius
            gradient: Gradient { GradientStop { position: 0; color: "#38ffffff" } GradientStop { position: 0.6; color: "#00ffffff" } }
        }
        AFocusRing { target: button }
    }
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            AIcon { visible: button.iconName !== ""; name: button.iconName; size: 15; color: button.ink; anchors.verticalCenter: parent.verticalCenter }
            AText { text: button.text; color: button.ink; font.weight: Font.Medium; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
