// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// Frame of an internal page: heading, actions, scrolling content. The heading
// shrinks into a bar when the page is scrolled.
Rectangle {
    id: page
    default property alias content: column.data
    property string title
    property string note
    property alias actions: actionRow.data
    property alias lead: leadSlot.data   // above the heading, such as sections
    property int maxWidth: 1040
    property var tab                     // the WebTab that shows this page
    readonly property var win: tab?.win
    readonly property bool narrow: column.width < 720
    clip: true
    color: Theme.sheet; radius: Theme.glassy ? Theme.radiusSheet : 0
    Glow { x: (parent.width - width) / 2; y: -height * 0.62; width: Math.max(900, parent.width * 0.9); height: 620; opacity: 0.55 }
    Image { anchors.fill: parent; visible: !Theme.strong; source: "qrc:/grain.png"; fillMode: Image.Tile; opacity: Theme.dark ? 0.4 : 0.25 }
    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.y + column.height + Theme.gap6
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AScrollBar {}
        Item { id: leadSlot; x: column.x; y: 28; width: column.width; height: childrenRect.height }
        AText { id: head; x: column.x; y: leadSlot.height ? leadSlot.y + leadSlot.height + 26 : 44; text: page.title; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; font.letterSpacing: -0.6 }
        AText { id: sub; x: column.x; anchors { top: head.bottom; topMargin: 5 } width: column.width - (page.narrow ? 0 : actionRow.width + 20); visible: text !== ""; text: page.note; color: Theme.textMuted; wrapMode: Text.Wrap; maximumLineCount: 3 }
        Row { id: actionRow; spacing: Theme.gap2; x: page.narrow ? column.x : column.x + column.width - width; y: page.narrow ? (sub.visible ? sub.y + sub.height : head.y + head.height) + 14 : head.y }
        Column {
            id: column
            width: Math.min(page.maxWidth, page.width - 2 * Theme.gap5)
            x: (page.width - width) / 2
            y: (page.narrow && actionRow.width > 0 ? actionRow.y + actionRow.height : sub.visible ? sub.y + sub.height : head.y + head.height) + 26
            spacing: Theme.gap4
        }
    }
    Rectangle {
        width: parent.width; height: 46; color: Qt.alpha(Theme.page, 0.94); radius: page.radius
        opacity: flick.contentY > head.y + head.height - 20 ? 1 : 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.fast } }
        AText { anchors.centerIn: parent; text: page.title; font.weight: Font.DemiBold }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
        TapHandler { onTapped: flick.contentY = 0 }
    }
}
