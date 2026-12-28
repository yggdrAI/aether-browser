// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Surface with a title line; children are stacked below it.
Rectangle {
    id: card
    default property alias content: column.data
    property string title
    property string note
    property alias spacing: column.spacing
    property int pad: Theme.gap4
    implicitHeight: column.y + column.height + pad
    radius: Theme.radiusLarge
    color: Theme.card
    border.color: Theme.line
    AText { id: head; visible: card.title !== ""; x: card.pad; y: card.pad; width: parent.width - 2 * card.pad; text: card.title; font.weight: Font.DemiBold; font.pixelSize: 14 }
    AText {
        id: sub
        visible: card.note !== ""
        x: card.pad; anchors.top: head.visible ? head.bottom : card.top; anchors.topMargin: head.visible ? 3 : card.pad
        width: parent.width - 2 * card.pad
        text: card.note; color: Theme.textFaint; font.pixelSize: Theme.small; wrapMode: Text.Wrap; elide: Text.ElideNone
    }
    Column {
        id: column
        x: card.pad
        y: sub.visible ? sub.y + sub.height + Theme.gap3 : head.visible ? head.y + head.height + Theme.gap3 : card.pad
        width: parent.width - 2 * card.pad
        spacing: Theme.gap2
    }
}
