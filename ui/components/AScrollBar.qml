// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Controls.Basic
import Aether.UI

ScrollBar {
    id: bar
    policy: ScrollBar.AsNeeded
    implicitWidth: 10; padding: 2
    contentItem: Rectangle {
        radius: 3; color: bar.pressed ? Theme.accent : Theme.textFaint
        opacity: bar.size >= 1 ? 0 : bar.active || bar.hovered ? 0.6 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.normal } }
    }
}
