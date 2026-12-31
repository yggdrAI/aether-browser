// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// Show it by setting `visible`. The pop-up itself exists only meanwhile: with
// dozens of buttons in a window, building them all ahead costs a visible part of the start.
Item {
    id: hint
    property string text
    property int delay: 500
    Loader {
        active: hint.visible && hint.text !== ""
        sourceComponent: ToolTip {
            id: tip
            parent: hint.parent
            visible: true
            text: hint.text
            delay: hint.delay
            timeout: 8000
            padding: 0
            leftPadding: 10; rightPadding: 10; topPadding: 6; bottomPadding: 6
            contentItem: AText { text: tip.text; font.pixelSize: Theme.small; wrapMode: Text.Wrap; elide: Text.ElideNone }
            background: Rectangle { color: Theme.raised; radius: Theme.radiusSmall; border.color: Theme.lineStrong }
            enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } NumberAnimation { property: "scale"; from: Theme.shrunk(0.92); to: 1; duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce } }
        }
    }
}
