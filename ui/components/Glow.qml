// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Shapes

// Soft light, drawn as one gradient: no blur, no cost per frame.
Item {
    id: glow
    property color color: Theme.glow
    Shape {
        width: 400; height: 400
        transform: Scale { xScale: glow.width / 400; yScale: glow.height / 400 }
        ShapePath {
            strokeWidth: -1
            fillGradient: RadialGradient {
                centerX: 200; centerY: 200; centerRadius: 200; focalX: 200; focalY: 200
                GradientStop { position: 0; color: glow.color }
                GradientStop { position: 0.35; color: Qt.alpha(glow.color, glow.color.a * 0.52) }
                GradientStop { position: 0.7; color: Qt.alpha(glow.color, glow.color.a * 0.13) }
                GradientStop { position: 1; color: Qt.alpha(glow.color, 0) }
            }
            PathRectangle { width: 400; height: 400 }
        }
    }
}
