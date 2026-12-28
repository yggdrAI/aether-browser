// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("Reading list")
    lead: LibrarySections { host: page }
    readonly property var all: Library.readingRevision, Library.reading().filter(r => (r.title + " " + r.url).toLowerCase().includes(search.text.trim().toLowerCase()))
    actions: [ AField { id: search; iconName: "search"; placeholderText: qsTr("Search the reading list") } ]
    EmptyState { visible: !page.all.length; iconName: "book-open"; text: search.text ? qsTr("Nothing found") : qsTr("Nothing to read yet"); note: search.text ? "" : qsTr("%1 keeps the page you are on for later. Opening it here marks it as read.").arg(Shortcuts.sequence("readLater")) }
    component Part: Column {
        id: part
        property var pages: []
        property string label
        width: parent.width; visible: pages.length > 0
        SectionLabel { x: 12; height: 30; text: part.label }
        Repeater {
            model: part.pages
            LinkRow {
                id: row
                required property var modelData
                win: page.win; url: modelData.url; title: modelData.title; opacity: modelData.done ? 0.65 : 1
                onOpened: Library.setReadingDone(modelData.url, true)
                IconButton { iconName: row.modelData.done ? "undo-2" : "check"; tip: row.modelData.done ? qsTr("Mark as unread") : qsTr("Mark as read"); width: 28; height: 28; iconSize: 14; onClicked: Library.setReadingDone(row.modelData.url, !row.modelData.done) }
                IconButton { iconName: "x"; tip: qsTr("Remove"); width: 28; height: 28; iconSize: 14; onClicked: Library.removeReading(row.modelData.url) }
            }
        }
    }
    Part { label: qsTr("Unread"); pages: page.all.filter(r => !r.done) }
    Part { label: qsTr("Read"); pages: page.all.filter(r => r.done) }
}
