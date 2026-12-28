// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Controls.Basic
import Aether.UI

// A figure with its name; a click shows its history.
AbstractButton {
    id: fig
    property string label
    property string value
    property string note
    property bool big: false
    property bool chosen: false
    property bool passive: false
    height: 96
    hoverEnabled: !passive
    Accessible.name: label + " " + value
    HoverHandler { enabled: !fig.passive; cursorShape: Qt.PointingHandCursor }
    background: AFocusRing { target: fig }
    contentItem: Item {
        Row {
            spacing: 7
            Rectangle { width: 6; height: 6; radius: 3; visible: fig.chosen; color: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
            AText { text: fig.label; font.pixelSize: Theme.small; color: fig.chosen || fig.hovered ? Theme.text : Theme.textMuted }
        }
        AText { y: fig.big ? 18 : 24; text: fig.value; font.pixelSize: fig.big ? Theme.hero : Theme.heading; font.weight: fig.big ? Font.Light : Font.Normal; font.letterSpacing: -1 }
        AText { y: 74; width: parent.width - 10; text: fig.note; font.pixelSize: Theme.small; color: Theme.textFaint }
    }
}
