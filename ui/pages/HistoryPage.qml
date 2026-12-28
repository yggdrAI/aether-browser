// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("History")
    lead: LibrarySections { host: page }
    note: Prefs.saveHistory ? "" : qsTr("Saving is switched off in the privacy settings.")
    property int limit: 150
    readonly property var entries: Library.historyRevision, Library.history(search.text, limit)
    actions: [
        AField { id: search; iconName: "search"; placeholderText: qsTr("Search history"); onTextChanged: page.limit = 150 },
        AButton { id: clear; text: qsTr("Clear"); iconName: "trash-2"; onClicked: menu.show([
            { text: qsTr("Last hour"), run: () => Library.clearHistory(1) }, { text: qsTr("Last 24 hours"), run: () => Library.clearHistory(24) }, { text: qsTr("Last 7 days"), run: () => Library.clearHistory(168) },
            null, { text: qsTr("Everything"), danger: true, run: () => sure.open() }], 0, height + 4); AMenu { id: menu; width: 180 } }
    ]
    ADialog { id: sure; title: qsTr("Delete the whole history?"); message: qsTr("This cannot be undone. Bookmarks and cookies stay."); confirmText: qsTr("Delete"); danger: true; onConfirmed: Library.clearHistory(0) }
    EmptyState { visible: !page.entries.length; iconName: "history"; text: search.text ? qsTr("Nothing found") : qsTr("No history yet") }
    Column {
        width: parent.width
        Repeater {
            model: page.entries
            Column {
                id: entry
                required property var modelData
                required property int index
                readonly property string day: Qt.formatDate(modelData.time, "yyyyMMdd")
                width: parent.width
                AText {
                    visible: entry.index === 0 || entry.day !== Qt.formatDate(page.entries[entry.index - 1]?.time, "yyyyMMdd")
                    topPadding: 14; bottomPadding: 6; font.weight: Font.DemiBold; color: Theme.textMuted
                    text: entry.day === Qt.formatDate(new Date(), "yyyyMMdd") ? qsTr("Today") : entry.modelData.time.toLocaleDateString(Qt.locale(), "dddd, d MMMM")
                }
                LinkRow {
                    win: page.win; url: entry.modelData.url; title: entry.modelData.title
                    lead: Qt.formatTime(entry.modelData.time, "HH:mm")
                    IconButton { iconName: "x"; tip: qsTr("Remove"); width: 28; height: 28; iconSize: 14; onClicked: Library.forget(entry.modelData.url) }
                }
            }
        }
    }
    AButton { visible: page.entries.length === page.limit; text: qsTr("Show more"); anchors.horizontalCenter: parent.horizontalCenter; onClicked: page.limit += 300 }
}
