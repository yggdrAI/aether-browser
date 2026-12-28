// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Shapes
import Aether.UI

// Rounds the page by covering its corners. A mask over the live web view
// would cost a render pass per frame, and it went blank when Chromium
// replaced its surface.
Item {
    id: corners
    property color color: Theme.chrome
    property real radius: 12
    component Corner: Shape {
        width: corners.radius; height: corners.radius
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1; fillColor: corners.color
            startX: 0; startY: 0
            PathLine { x: corners.radius; y: 0 }
            PathArc { x: 0; y: corners.radius; radiusX: corners.radius; radiusY: corners.radius; direction: PathArc.Counterclockwise }
            PathLine { x: 0; y: 0 }
        }
    }
    Corner {}
    Corner { x: corners.width - width; rotation: 90 }
    Corner { x: corners.width - width; y: corners.height - height; rotation: 180 }
    Corner { y: corners.height - height; rotation: 270 }
}
