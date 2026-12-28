// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

// What the glass lies on: charcoal, light in the colour of the workspace, and
// a fine grain that keeps the gradients free of bands.
Item {
    id: back
    property color tone: Theme.chrome
    property real radius: 0
    property real strength: 1
    clip: true
    Rectangle { anchors.fill: parent; radius: back.radius; color: back.tone }
    Glow { x: -width * 0.42; y: -height * 0.45; width: Math.max(700, back.width * 0.75); height: width * 0.8; opacity: back.strength }
    Glow { x: back.width - width * 0.55; y: back.height - height * 0.5; width: Math.max(600, back.width * 0.6); height: width * 0.8; color: Theme.glowCool; opacity: back.strength }
    Image { anchors.fill: parent; visible: !Theme.strong; source: "qrc:/grain.png"; fillMode: Image.Tile; opacity: Theme.dark ? 0.5 : 0.35 }
}
