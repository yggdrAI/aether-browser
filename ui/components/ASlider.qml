// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

Slider {
    id: slider
    implicitWidth: 200; implicitHeight: 24
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle {
        x: slider.leftPadding; y: (slider.height - height) / 2
        width: slider.availableWidth; height: 4; radius: 2
        color: Theme.pressed
        Rectangle { width: slider.visualPosition * parent.width; height: parent.height; radius: 2; color: Theme.accent }
    }
    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: (slider.height - height) / 2
        width: 16; height: 16; radius: 8
        color: Theme.accent
        border { width: 3; color: Theme.dark ? "#ffffff" : Theme.card }
        AFocusRing { target: slider; radius: 10 }
    }
}
