// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    property var sessions: App.savedSessions()
    Connections { target: App; function onSessionsChanged() { section.sessions = App.savedSessions(); } }
    function keep() { if (!name.text.trim()) return; App.saveSessionAs(name.text); win.toast(qsTr("Session saved"), "good"); name.clear(); }
    ACard {
        width: parent.width; title: qsTr("Save the open tabs"); note: qsTr("Keeps all windows with their tabs, groups and history under a name. Private windows are left out.")
        Row { width: parent.width; spacing: Theme.gap2
            AField { id: name; width: Math.min(300, parent.width - 90); placeholderText: qsTr("Name, for example: Trip to Lisbon"); onAccepted: section.keep() }
            AButton { kind: "primary"; text: qsTr("Save"); enabled: name.text.trim() !== ""; onClicked: section.keep() } }
    }
    ACard {
        width: parent.width; title: qsTr("Saved sessions")
        AText { visible: !section.sessions.length; text: qsTr("None yet"); color: Theme.textFaint }
        Repeater {
            model: section.sessions
            ASettingRow {
                id: row
                required property var modelData
                label: modelData.name; note: qsTr("%1 tabs, %2").arg(modelData.tabs).arg(Qt.formatDateTime(new Date(modelData.created), Qt.locale().dateFormat(Locale.LongFormat)))
                Row { spacing: 6
                    AButton { text: qsTr("Open"); onClicked: App.openSavedSession(row.modelData.name) }
                    IconButton { height: 34; iconName: "trash-2"; tip: qsTr("Delete"); onClicked: App.deleteSavedSession(row.modelData.name) } }
            }
        }
    }
}
