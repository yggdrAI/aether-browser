// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

TextField {
    id: field
    property string iconName
    property bool failed: false
    implicitHeight: Theme.control
    implicitWidth: 240
    leftPadding: iconName ? 34 : 12; rightPadding: 12
    color: Theme.text
    placeholderTextColor: Theme.textFaint
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentInk
    selectByMouse: true
    font.family: Theme.sans; font.pixelSize: Theme.body
    verticalAlignment: TextInput.AlignVCenter
    background: Rectangle {
        radius: Theme.radius
        color: Theme.field
        border.color: field.failed ? Theme.bad : field.activeFocus ? Theme.accentLine : Theme.line
        Behavior on border.color { ColorAnimation { duration: Theme.fast } }
        AIcon { visible: field.iconName !== ""; name: field.iconName; size: 15; x: 11; anchors.verticalCenter: parent.verticalCenter; color: Theme.textFaint }
    }
}
