// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// The favicon, or the site's first letter on a colour of its own.
Item {
    id: badge
    property url icon
    property string host
    property int size: 18
    width: size; height: size
    Rectangle { // dark icons would vanish on the dark theme
        visible: image.visible && Theme.dark
        anchors.fill: parent; radius: 4; color: "#d9ffffff"
    }
    Image {
        id: image
        anchors.fill: parent; anchors.margins: Theme.dark ? 1.5 : 0
        source: badge.icon
        sourceSize: Qt.size(badge.size * 2, badge.size * 2)
        asynchronous: true
        visible: status === Image.Ready
    }
    Rectangle {
        anchors.fill: parent
        visible: !image.visible
        radius: badge.size * 0.28
        color: Theme.hostColor(badge.host)
        AText {
            anchors.centerIn: parent
            text: (badge.host || "?").charAt(0).toUpperCase()
            color: "#ffffff"; font.pixelSize: badge.size * 0.58; font.weight: Font.DemiBold
        }
    }
}
