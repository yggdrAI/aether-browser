// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("Bookmarks")
    lead: LibrarySections { host: page }
    property string space: ""
    readonly property var entries: Library.bookmarksRevision, Library.bookmarks(space, search.text)
    onWinChanged: if (win) space = win.tabs.workspace
    actions: [
        AField { id: search; iconName: "search"; placeholderText: qsTr("Search bookmarks") },
        IconButton { iconName: "ellipsis"; tip: qsTr("Import and export"); height: 34; onClicked: menu.show([
            { text: qsTr("Import from a file"), icon: "download", run: () => importFile.open() }, { text: qsTr("Export to a file"), icon: "upload", run: () => exportFile.open() }], -206, height + 4)
            AMenu { id: menu } }
    ]
    FileDialog { id: importFile; nameFilters: [qsTr("Bookmark files (*.html *.htm)")]; onAccepted: { const n = Library.importBookmarks(selectedFile, page.win.tabs.workspace); page.win.toast(n < 0 ? qsTr("The file could not be read") : qsTr("%1 bookmarks added").arg(n), n < 0 ? "warning" : "good"); } }
    FileDialog { id: exportFile; fileMode: FileDialog.SaveFile; defaultSuffix: "html"; nameFilters: [qsTr("Bookmark files (*.html)")]; onAccepted: { const n = Library.exportBookmarks(selectedFile); page.win.toast(n < 0 ? qsTr("The file could not be written") : qsTr("%1 bookmarks exported").arg(n), n < 0 ? "warning" : "good"); } }
    ADialog {
        id: edit
        property int markId
        title: qsTr("Edit bookmark"); confirmText: qsTr("Save"); canConfirm: name.text.trim() !== "" && /^[a-z]+:/.test(address.text)
        AField { id: name; width: parent.width; placeholderText: qsTr("Name") }
        AField { id: address; width: parent.width; placeholderText: qsTr("Address") }
        onConfirmed: Library.editBookmark(markId, name.text, address.text)
    }
    ASegments {
        width: Math.min(implicitWidth, parent.width)
        value: page.space
        options: { Workspaces.revision; const o = [{ value: "", label: qsTr("All") }]; for (let i = 0; i < Workspaces.count; ++i) { const w = Workspaces.get(Workspaces.idAt(i)); o.push({ value: w.id, label: w.name, icon: w.icon }); } return o; }
        onPicked: v => page.space = v
    }
    EmptyState { visible: !page.entries.length; iconName: "bookmark"; text: search.text ? qsTr("Nothing found") : qsTr("No bookmarks here"); note: search.text ? "" : qsTr("%1 keeps the page you are on in the current workspace.").arg(Shortcuts.sequence("bookmark")) }
    Column {
        width: parent.width
        Repeater {
            model: page.entries
            LinkRow {
                id: mark
                required property var modelData
                win: page.win; url: modelData.url; title: modelData.title
                tail: page.space ? "" : Workspaces.get(modelData.workspace).name ?? ""
                IconButton { iconName: "pencil"; tip: qsTr("Edit"); width: 28; height: 28; iconSize: 14; onClicked: { edit.markId = mark.modelData.id; name.text = mark.modelData.title; address.text = mark.modelData.url; edit.open(); } }
                IconButton { iconName: "trash-2"; tip: qsTr("Delete"); width: 28; height: 28; iconSize: 14; onClicked: { const m = mark.modelData; Library.removeBookmark(m.url, m.workspace); page.win.toast(qsTr("Bookmark deleted"), "info", qsTr("Undo"), () => Library.addBookmark(m.url, m.title, m.workspace)); } }
            }
        }
    }
}
