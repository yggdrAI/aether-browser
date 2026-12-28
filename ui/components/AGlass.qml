// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// The one material of cards, tiles and bars: a pane lit from above.
Rectangle {
    id: glass
    property bool hovered: false
    property bool flat: false
    radius: Theme.radiusLarge
    border.color: hovered ? Theme.lineStrong : Theme.line
    gradient: Gradient {
        GradientStop { position: 0; color: glass.hovered ? Theme.glassHover : Theme.glassTop; Behavior on color { ColorAnimation { duration: Theme.fast } } }
        GradientStop { position: 1; color: Theme.glassBottom }
    }
    Rectangle {
        visible: !glass.flat && glass.height > 20
        x: glass.radius; width: parent.width - 2 * x; height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.3; color: Theme.shine }
            GradientStop { position: 1; color: "transparent" }
        }
    }
}
