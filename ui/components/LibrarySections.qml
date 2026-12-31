// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// The way between bookmarks, history, reading list and downloads.
ASegments {
    id: sections
    required property var host
    width: Math.min(implicitWidth, parent?.width ?? implicitWidth)
    value: host.tab?.pageName
    options: [{ value: "bookmarks", label: qsTr("Bookmarks"), icon: "bookmark" }, { value: "reading", label: qsTr("Reading list"), icon: "book-open" },
        { value: "history", label: qsTr("History"), icon: "history" }, { value: "downloads", label: qsTr("Downloads"), icon: "download" }]
    onPicked: v => host.win.tabs.set(host.tab.tabId, "url", "aether://" + v)
}
