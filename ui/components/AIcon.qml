// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Window

// A Lucide icon in any colour, sharp at every scale.
Image {
    id: icon
    property string name
    property int size: 17
    property color color: Theme.textMuted
    width: size; height: size
    sourceSize: Qt.size(Math.ceil(size * Screen.devicePixelRatio), Math.ceil(size * Screen.devicePixelRatio))
    source: name ? "image://lucide/" + name + "/" + String(color).slice(1) : ""
    fillMode: Image.PreserveAspectFit
}
