// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

ToolTip {
    id: tip
    delay: 500
    timeout: 8000
    padding: 0
    leftPadding: 10; rightPadding: 10; topPadding: 6; bottomPadding: 6
    contentItem: AText { text: tip.text; font.pixelSize: Theme.small; wrapMode: Text.Wrap; elide: Text.ElideNone }
    background: Rectangle { color: Theme.raised; radius: Theme.radiusSmall; border.color: Theme.lineStrong }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fast } }
    exit: Transition { NumberAnimation { property: "opacity"; to: 0; duration: Theme.fast } }
}
