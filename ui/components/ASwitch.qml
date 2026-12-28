// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// Shows a value it does not own: `on` in, `flipped(on)` out.
AbstractButton {
    id: sw
    property bool on: false
    signal flipped(bool on)
    implicitWidth: 40; implicitHeight: 23
    onClicked: flipped(!on)
    Accessible.role: Accessible.CheckBox
    Accessible.checked: on
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle {
        radius: height / 2
        color: sw.on ? Theme.accent : Theme.pressed
        border.color: sw.on ? "transparent" : Theme.lineStrong
        Behavior on color { ColorAnimation { duration: Theme.normal } }
        AFocusRing { target: sw; radius: height / 2 }
    }
    contentItem: Item {
        Rectangle {
            width: 17; height: 17; radius: 9
            anchors.verticalCenter: parent.verticalCenter
            x: sw.on ? parent.width - width - 3 : 3
            color: sw.on ? Theme.accentInk : Theme.textMuted
            Behavior on x { NumberAnimation { duration: Theme.normal; easing.type: Easing.OutCubic } }
        }
    }
}
