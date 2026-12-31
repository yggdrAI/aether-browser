// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

// Frosted glass over a Frosting, which holds the picture of what is behind.
ShaderEffect {
    id: pane
    required property var behind
    property var follow              // anything that moves the pane without moving it in its parent
    property real radius: Theme.radiusLarge
    property color tint: Theme.frostTint
    property real rim: Prefs.glassShine
    readonly property real blur: 2 + Prefs.glassBlur * 30
    readonly property vector2d extent: Qt.vector2d(Math.max(1, width), Math.max(1, height))
    readonly property vector2d texel: Qt.vector2d(1 / Math.max(1, behind.textureSize.width), 1 / Math.max(1, behind.textureSize.height))
    readonly property rect area: {
        follow; x; y;
        const of = behind.sourceItem;
        if (!of || !of.width || !of.height) return Qt.rect(0, 0, 1, 1);
        const p = mapToItem(of, 0, 0);
        return Qt.rect(p.x / of.width, p.y / of.height, width / of.width, height / of.height);
    }
    property var source: behind
    fragmentShader: "qrc:/shaders/frost.frag.qsb"
}
