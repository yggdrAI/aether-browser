// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic
import QtQuick.Effects

// Floating panel; the base of menus, dialogs and drop-downs.
Popup {
    id: popup
    padding: 6
    margins: 8
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Item {
        RectangularShadow { anchors.fill: panel; radius: panel.radius; blur: 44; offset.y: 16; color: Theme.shadow }
        Rectangle {
            id: panel
            anchors.fill: parent
            radius: Theme.radius + 5
            gradient: Gradient { GradientStop { position: 0; color: Qt.lighter(Theme.raised, Theme.dark ? 1.18 : 1) } GradientStop { position: 0.5; color: Theme.raised } }
            border.color: Theme.lineStrong
            Rectangle { x: parent.radius; width: parent.width - 2 * x; height: 1; color: Theme.shine; opacity: 0.6 }
        }
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast }
        NumberAnimation { property: "scale"; from: 0.965; to: 1; duration: Theme.normal; easing.type: Theme.ease }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
}
