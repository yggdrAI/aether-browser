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
    AIcon { name: empty.iconName; size: 34; color: Theme.textFaint; anchors.horizontalCenter: parent.horizontalCenter }
    AText { text: empty.text; font.weight: Font.Medium; anchors.horizontalCenter: parent.horizontalCenter }
    AText { text: empty.note; visible: text !== ""; color: Theme.textFaint; width: Math.min(parent.width, 420); horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; anchors.horizontalCenter: parent.horizontalCenter }
}
