// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

Column {
    id: empty
    property string iconName
    property string text
    property string note
    width: parent?.width ?? 0
    topPadding: 60; bottomPadding: 60
    spacing: 8
    Item {
        width: 84; height: 84; anchors.horizontalCenter: parent.horizontalCenter
        Glow { anchors.centerIn: parent; width: 260; height: 200 }
        AGlass { anchors.fill: parent; radius: 26 }
        AIcon { anchors.centerIn: parent; name: empty.iconName; size: 30; color: Theme.accentText }
    }
    Item { width: 1; height: 4 }
    AText { text: empty.text; font.pixelSize: Theme.title; font.weight: Font.DemiBold; anchors.horizontalCenter: parent.horizontalCenter }
    AText { text: empty.note; visible: text !== ""; color: Theme.textFaint; width: Math.min(parent.width, 420); horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; anchors.horizontalCenter: parent.horizontalCenter }
}
