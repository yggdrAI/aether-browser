// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick

// Edges to resize a window that has no frame from the desktop.
Item {
    id: edges
    required property var win
    anchors.fill: parent
    Repeater {
        model: [[Qt.LeftEdge, Qt.SizeHorCursor], [Qt.RightEdge, Qt.SizeHorCursor], [Qt.TopEdge, Qt.SizeVerCursor], [Qt.BottomEdge, Qt.SizeVerCursor],
            [Qt.LeftEdge | Qt.TopEdge, Qt.SizeFDiagCursor], [Qt.RightEdge | Qt.BottomEdge, Qt.SizeFDiagCursor], [Qt.RightEdge | Qt.TopEdge, Qt.SizeBDiagCursor], [Qt.LeftEdge | Qt.BottomEdge, Qt.SizeBDiagCursor]]
        MouseArea {
            required property var modelData
            readonly property int side: modelData[0]
            readonly property bool corner: (side & (Qt.LeftEdge | Qt.RightEdge)) && (side & (Qt.TopEdge | Qt.BottomEdge))
            width: side & (Qt.LeftEdge | Qt.RightEdge) ? (corner ? 12 : 5) : edges.width
            height: side & (Qt.TopEdge | Qt.BottomEdge) ? (corner ? 12 : 5) : edges.height
            x: side & Qt.RightEdge ? edges.width - width : 0
            y: side & Qt.BottomEdge ? edges.height - height : 0
            cursorShape: modelData[1]
            onPressed: edges.win.startSystemResize(side)
        }
    }
}
