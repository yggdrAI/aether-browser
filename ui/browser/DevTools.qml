// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Window
import QtWebEngine
import Aether.UI

// Chromium's developer tools for one page, in a window of their own.
Window {
    id: tools
    required property WebEngineView target
    width: 1100; height: 720
    visible: true
    title: qsTr("Developer tools: %1").arg(target?.title ?? "")
    color: Theme.page
    onTargetChanged: if (!target) close()
    onClosing: destroy()
    WebEngineView { anchors.fill: parent; inspectedView: tools.target; onWindowCloseRequested: tools.close() }
}
