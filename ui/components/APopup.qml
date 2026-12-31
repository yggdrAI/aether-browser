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
        // The glass looks at the window as it was when this opened.
        readonly property var behind: Theme.frosted && GraphicsInfo.api !== GraphicsInfo.Software ? Window.window?.frosting ?? null : null
        id: back
        Loader {
            anchors.fill: parent; active: back.behind !== null && popup.visible
            sourceComponent: Frost {
                // Held while this is open, whichever way it goes away.
                readonly property var host: Window.window
                property var held: null
                Component.onCompleted: { held = host; held?.openGlass(); }
                Component.onDestruction: held?.closeGlass()
                behind: back.behind; radius: panel.radius; follow: [popup.x, popup.y, popup.width, popup.height] }
        }
        Rectangle {
            id: panel
            visible: back.behind === null
            anchors.fill: parent
            radius: Theme.radius + 5
            gradient: Gradient { GradientStop { position: 0; color: Qt.lighter(Theme.raised, Theme.dark ? 1.18 : 1) } GradientStop { position: 0.5; color: Theme.raised } }
            border.color: Theme.lineStrong
            Rectangle { x: parent.radius; width: parent.width - 2 * x; height: 1; color: Theme.shine; opacity: 0.6 }
        }
    }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast }
        NumberAnimation { property: "scale"; from: Theme.shrunk(0.94); to: 1; duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce }
    }
    exit: Transition { // leaving is quicker than coming
        NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast }
        NumberAnimation { property: "scale"; to: Theme.shrunk(0.98); duration: Theme.fast; easing.type: Easing.InCubic }
    }
}
