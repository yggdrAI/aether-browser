// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

AbstractButton {
    id: button
    property string iconName
    property string tip
    property bool active: false
    property int iconSize: 17
    property color iconColor: active ? Theme.accentText : hovered ? Theme.text : Theme.textMuted
    implicitWidth: 32; implicitHeight: 32
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : 0.35
    Accessible.name: tip
    HoverHandler { cursorShape: button.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: button.down ? Theme.pressed : button.active ? Theme.accentSoft : button.hovered ? Theme.hover : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.fast } }
        AFocusRing { target: button }
    }
    contentItem: Item {
        AIcon {
            anchors.centerIn: parent
            name: button.iconName; size: button.iconSize; color: button.iconColor
            scale: button.down ? 0.88 : 1
            Behavior on scale { NumberAnimation { duration: Theme.fast; easing.type: Easing.OutCubic } }
        }
    }
    ATooltip { visible: button.hovered && button.tip !== "" && !button.down; text: button.tip }
}
