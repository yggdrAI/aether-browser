// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Shapes
import Aether.Core
import Aether.UI

// Rounds the page: the corners are cut out and filled with the colour around it.
// The software renderer cannot cut, so there the colour has to be opaque.
Item {
    id: corners
    property color color: Theme.chrome
    property real radius: 12
    readonly property bool cuts: GraphicsInfo.api !== GraphicsInfo.Software
    CornerCutter { visible: corners.cuts; anchors.fill: parent; radius: corners.radius }
    component Corner: Shape {
        width: corners.radius; height: corners.radius
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: -1; fillColor: corners.cuts ? corners.color : Qt.rgba(corners.color.r, corners.color.g, corners.color.b, 1)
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
