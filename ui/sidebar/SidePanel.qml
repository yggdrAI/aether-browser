// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// Bookmarks, reading list, history or downloads next to the page.
Item {
    id: panel
    required property var win
    required property string kind
    property string label
    property bool closable: false
    signal closed
    readonly property string words: field.text.trim()
    readonly property var entries: {
        switch (kind) {
        case "bookmarks": return Library.bookmarksRevision, Library.bookmarks(win.tabs.workspace, words);
        case "history": return Library.historyRevision, Library.history(words, 80);
        case "reading": return Library.readingRevision, Library.reading().filter(r => (r.title + r.url).toLowerCase().includes(words.toLowerCase()));
        }
        return [];
    }
    function drop(e) {
        if (kind === "bookmarks") Library.removeBookmark(e.url, e.workspace);
        else if (kind === "history") Library.forget(e.url);
        else Library.removeReading(e.url);
    }
    onKindChanged: field.clear()
    AText { x: 6; height: 30; text: panel.label; font.weight: Font.DemiBold }
    Row {
        anchors.right: parent.right
        IconButton { visible: panel.kind === "reading"; width: 30; height: 30; iconSize: 16; iconName: "plus"; tip: qsTr("Add this page"); enabled: !!panel.win.currentTab && !panel.win.currentTab.internal; onClicked: panel.win.commands.readLater() }
        IconButton { width: 30; height: 30; iconSize: 15; iconName: "external-link"; tip: qsTr("Open as a page"); onClicked: panel.win.openPage(panel.kind) }
        IconButton { visible: panel.closable; width: 30; height: 30; iconSize: 15; iconName: "x"; tip: qsTr("Close the panel"); onClicked: panel.closed() }
    }
    AField { id: field; visible: panel.kind !== "downloads"; y: 36; width: parent.width; height: 32; iconName: "search"; placeholderText: qsTr("Search") }
    ListView {
        id: list
        anchors { top: field.visible ? field.bottom : parent.top; topMargin: field.visible ? 8 : 38; bottom: parent.bottom }
        width: parent.width; clip: true; spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AScrollBar { implicitWidth: 6; padding: 1 }
        model: panel.kind === "downloads" ? Downloads : panel.entries
        delegate: panel.kind === "downloads" ? file : link
        Column {
            visible: list.count === 0; width: parent.width - 20; x: 10; y: 34; spacing: 6
            AIcon { anchors.horizontalCenter: parent.horizontalCenter; size: 22; color: Theme.textFaint; name: ({ bookmarks: "bookmark", history: "history", reading: "book-open", downloads: "download" })[panel.kind] ?? "file" }
            AText {
                width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Theme.textFaint; font.pixelSize: Theme.small
                text: panel.words ? qsTr("Nothing found") : ({ bookmarks: qsTr("Pages you bookmark in this workspace appear here."), history: qsTr("Pages you visit appear here."),
                    reading: qsTr("Keep pages for later with %1.").arg(Shortcuts.sequence("readLater")), downloads: qsTr("Files you download appear here.") })[panel.kind] ?? ""
            }
        }
    }
    Component {
        id: link
        Rectangle {
            id: row
            required property var modelData
            width: ListView.view.width; height: 44; radius: Theme.radius
            color: over.hovered ? Theme.hover : "transparent"
            Accessible.role: Accessible.Link; Accessible.name: modelData.title || modelData.url
            HoverHandler { id: over; cursorShape: Qt.PointingHandCursor }
            TapHandler { acceptedButtons: Qt.LeftButton | Qt.MiddleButton; onTapped: (p, b) => { if (panel.kind === "reading") Library.setReadingDone(row.modelData.url, true); if (b === Qt.MiddleButton) panel.win.openTab(row.modelData.url, true); else panel.win.go(row.modelData.url); } }
            SiteBadge { x: 10; anchors.verticalCenter: parent.verticalCenter; host: Theme.bareHost(row.modelData.url); opacity: row.modelData.done ? 0.5 : 1 }
            Column {
                x: 38; width: parent.width - x - (over.hovered ? 34 : 8); anchors.verticalCenter: parent.verticalCenter
                AText { width: parent.width; text: row.modelData.title || row.modelData.url; color: row.modelData.done ? Theme.textFaint : Theme.text }
                AText { width: parent.width; font.pixelSize: Theme.tiny; color: Theme.textFaint; text: Theme.bareHost(row.modelData.url) + (panel.kind === "history" ? "  ·  " + Qt.formatDateTime(row.modelData.time, "d MMM HH:mm") : row.modelData.done ? "  ·  " + qsTr("read") : "") }
            }
            IconButton { visible: over.hovered; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } width: 26; height: 26; iconSize: 13; iconName: "x"; tip: qsTr("Remove"); onClicked: panel.drop(row.modelData) }
        }
    }
    Component {
        id: file
        Rectangle {
            id: item
            required property int downloadId
            required property string name
            required property string status
            required property real received
            required property real total
            required property bool exists
            readonly property bool running: status === "running" || status === "paused"
            width: ListView.view.width; height: 46; radius: Theme.radius
            color: hover.hovered ? Theme.hover : "transparent"
            HoverHandler { id: hover }
            TapHandler { onTapped: item.status === "done" && item.exists ? Downloads.showInFolder(item.downloadId) : panel.win.openPage("downloads") }
            AIcon { x: 10; anchors.verticalCenter: parent.verticalCenter; name: item.status === "unconfirmed" ? "shield-alert" : item.running ? "download" : "file"; color: item.status === "unconfirmed" ? Theme.warning : item.running ? Theme.accentText : Theme.textMuted }
            Column {
                x: 38; width: parent.width - x - 8; anchors.verticalCenter: parent.verticalCenter; spacing: 2
                AText { width: parent.width; text: item.name; elide: Text.ElideMiddle }
                AText { width: parent.width; font.pixelSize: Theme.tiny; color: Theme.textFaint; text: item.running ? (item.total > 0 ? qsTr("%1 of %2").arg(Theme.bytes(item.received)).arg(Theme.bytes(item.total)) : Theme.bytes(item.received)) : item.status === "done" ? (item.exists ? Theme.bytes(item.total) : qsTr("Moved or deleted")) : item.status === "unconfirmed" ? qsTr("Needs your decision") : qsTr("Not finished") }
                Rectangle { visible: item.running; width: parent.width; height: 2; radius: 1; color: Theme.pressed; Rectangle { height: 2; radius: 1; color: Theme.accent; width: parent.width * (item.total > 0 ? item.received / item.total : 0) } }
            }
        }
    }
}
