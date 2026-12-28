// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// A link in a list; buttons given as children appear on hover.
Rectangle {
    id: row
    default property alias buttons: slot.data
    property var win
    property string url
    property string title
    property string lead
    signal opened
    property string tail
    width: parent?.width ?? 0; height: 44
    radius: Theme.radius
    color: hover.hovered ? Theme.hover : "transparent"
    HoverHandler { id: hover }
    MouseArea {
        anchors.fill: parent; acceptedButtons: Qt.LeftButton | Qt.MiddleButton; cursorShape: Qt.PointingHandCursor
        onClicked: mouse => { row.opened(); mouse.button === Qt.MiddleButton || (mouse.modifiers & Qt.ControlModifier) ? row.win.openTab(row.url, true) : row.win.openTab(row.url); }
    }
    AText { x: 12; height: parent.height; width: 40; visible: row.lead !== ""; text: row.lead; color: Theme.textFaint; font.pixelSize: Theme.small }
    SiteBadge { id: badge; x: row.lead ? 58 : 12; anchors.verticalCenter: parent.verticalCenter; host: Theme.bareHost(row.url) }
    AText { id: name; anchors { left: badge.right; leftMargin: 12 } height: parent.height; width: Math.min(implicitWidth, (parent.width - badge.x) * 0.55); text: row.title || row.url }
    AText { anchors { left: name.right; leftMargin: 12; right: hover.hovered ? slot.left : tail.left; rightMargin: 10 } height: parent.height; text: Theme.bareHost(row.url); color: Theme.textFaint; font.pixelSize: Theme.small }
    AText { id: tail; visible: !hover.hovered; anchors { right: parent.right; rightMargin: 12 } height: parent.height; text: row.tail; color: Theme.textFaint; font.pixelSize: Theme.small }
    Row { id: slot; visible: hover.hovered; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } }
}
