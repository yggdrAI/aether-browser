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
        RectangularShadow { anchors.fill: panel; radius: panel.radius; blur: 28; offset.y: 8; color: Theme.shadow }
        Rectangle {
            id: panel
            anchors.fill: parent
            radius: Theme.radius + 2
            color: Theme.raised
            border.color: Theme.lineStrong
        }
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast }
        NumberAnimation { property: "scale"; from: 0.97; to: 1; duration: Theme.normal; easing.type: Easing.OutCubic }
    }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
}
