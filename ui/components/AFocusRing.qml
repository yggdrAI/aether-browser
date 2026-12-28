// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Shown on controls reached with the keyboard.
Rectangle {
    property Item target: parent
    anchors.fill: parent
    anchors.margins: -2
    visible: target.visualFocus ?? target.activeFocus
    color: "transparent"
    radius: Theme.radius + 2
    border { width: 2; color: Theme.accentLine }
}
