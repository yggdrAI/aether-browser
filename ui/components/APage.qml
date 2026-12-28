// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// Frame of an internal page: heading, actions, scrolling content.
Rectangle {
    id: page
    default property alias content: column.data
    property string title
    property string note
    property alias actions: actionRow.data
    property int maxWidth: 980
    property var tab                     // the WebTab that shows this page
    readonly property var win: tab?.win
    color: Theme.page
    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.y + column.height + Theme.gap6
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        AText { id: head; x: column.x; y: 36; text: page.title; font.pixelSize: Theme.heading; font.weight: Font.DemiBold }
        AText { id: sub; x: column.x; anchors { top: head.bottom; topMargin: 4 } width: column.width - actionRow.width - 20; visible: text !== ""; text: page.note; color: Theme.textMuted; wrapMode: Text.Wrap; maximumLineCount: 3 }
        Row { id: actionRow; spacing: Theme.gap2; anchors { right: column.right; top: head.top } }
        Column {
            id: column
            width: Math.min(page.maxWidth, page.width - 2 * Theme.gap5)
            x: (page.width - width) / 2
            y: (sub.visible ? sub.y + sub.height : head.y + head.height) + Theme.gap5
            spacing: Theme.gap4
        }
    }
}
