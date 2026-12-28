// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Effects

// Bar with a sentence and a few actions: [{text|icon, primary?, run}]
Item {
    id: notice
    property string iconName
    property string text
    property var actions: []
    width: row.width + 24; height: 46
    anchors.horizontalCenter: parent?.horizontalCenter
    RectangularShadow { anchors.fill: bg; radius: bg.radius; blur: 24; offset.y: 6; color: Theme.shadow }
    Rectangle { id: bg; anchors.fill: parent; radius: Theme.radius + 2; color: Theme.raised; border.color: Theme.lineStrong }
    MouseArea { anchors.fill: parent } // clicks do not reach the page
    Row {
        id: row
        x: 14; anchors.verticalCenter: parent.verticalCenter; spacing: 10
        AIcon { name: notice.iconName; color: Theme.accentText; anchors.verticalCenter: parent.verticalCenter }
        AText { text: notice.text; width: Math.min(implicitWidth, 420); rightPadding: 6; anchors.verticalCenter: parent.verticalCenter }
        Repeater {
            model: notice.actions
            Loader {
                id: slot
                required property var modelData
                anchors.verticalCenter: parent?.verticalCenter
                sourceComponent: modelData.icon ? small : wide
                Component { id: small; IconButton { iconName: slot.modelData.icon; width: 28; height: 28; onClicked: slot.modelData.run() } }
                Component { id: wide; AButton { text: slot.modelData.text; height: 30; kind: slot.modelData.primary ? "primary" : "plain"; onClicked: slot.modelData.run() } }
            }
        }
    }
}
