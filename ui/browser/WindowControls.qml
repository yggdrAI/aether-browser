// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Window
import Aether.UI

// Minimise, maximise, close; for desktops where AETHER draws its own frame.
Row {
    id: controls
    required property var win
    spacing: 4
    component Knob: AbstractButton {
        id: knob
        property string iconName
        property bool closes: false
        width: 30; height: 30; hoverEnabled: true; focusPolicy: Qt.NoFocus
        background: Rectangle { radius: 15; color: knob.closes && knob.hovered ? Qt.alpha(Theme.bad, knob.down ? 0.95 : 0.8) : knob.down ? Theme.pressed : knob.hovered ? Theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: Theme.fast } } }
        contentItem: Item { AIcon { anchors.centerIn: parent; name: knob.iconName; size: knob.iconName === "square" ? 12 : 15; color: knob.closes && knob.hovered ? "#ffffff" : knob.hovered ? Theme.text : Theme.textMuted } }
    }
    Knob { iconName: "minus"; Accessible.name: qsTr("Minimise"); onClicked: controls.win.showMinimized() }
    Knob { iconName: controls.win.visibility === Window.Maximized ? "square-stack" : "square"; Accessible.name: qsTr("Maximise"); onClicked: controls.win.toggleMaximized() }
    Knob { iconName: "x"; closes: true; Accessible.name: qsTr("Close window"); onClicked: controls.win.close() }
}
