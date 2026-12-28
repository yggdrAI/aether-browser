// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    ACard {
        width: parent.width; title: qsTr("Search engines"); note: qsTr("Type “!” and the keyword to use an engine once, for example: !w black holes")
        Repeater {
            model: Address.engines
            Item {
                id: engine
                required property var modelData
                readonly property bool chosen: Prefs.searchEngine === modelData.id
                width: parent.width; height: 42
                Rectangle { width: 18; height: 18; radius: 9; anchors.verticalCenter: parent.verticalCenter; color: "transparent"; border { width: 2; color: engine.chosen ? Theme.accent : Theme.lineStrong } Rectangle { visible: engine.chosen; anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: Theme.accent } }
                AText { x: 32; height: parent.height; text: engine.modelData.name }
                AText { x: 200; height: parent.height; text: engine.modelData.keyword ? "!" + engine.modelData.keyword : ""; font.family: Theme.mono; color: Theme.textMuted }
                AText { x: 260; width: parent.width - x - 40; height: parent.height; text: engine.modelData.url; font.pixelSize: Theme.small; color: Theme.textFaint }
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Prefs.set("searchEngine", engine.modelData.id) }
                IconButton { visible: !engine.modelData.builtin; anchors { right: parent.right; verticalCenter: parent.verticalCenter } iconName: "trash-2"; tip: qsTr("Remove"); onClicked: Address.removeEngine(engine.modelData.id) }
            }
        }
    }
    ACard {
        width: parent.width; title: qsTr("While typing")
        SwitchRow { label: qsTr("Suggestions from the search engine"); note: Suggestions.supported ? qsTr("Sends what you type in the address bar to %1. Never in private windows, and never text that looks like an address or a long number.").arg(Address.engineName) : qsTr("%1 offers none that AETHER can use.").arg(Address.engineName); pref: "searchSuggestions" }
    }
    ACard {
        width: parent.width; title: qsTr("Add an engine"); note: qsTr("Put %s where the search terms belong.")
        Row { width: parent.width; spacing: Theme.gap2
            AField { id: name; width: 150; placeholderText: qsTr("Name") }
            AField { id: keyword; width: 100; placeholderText: qsTr("Keyword") }
            AField { id: address; width: parent.width - 350; placeholderText: "https://example.com/?q=%s" }
            AButton { text: qsTr("Add"); kind: "primary"; onClicked: { problem.text = Address.addEngine(name.text, keyword.text, address.text); if (!problem.text) { name.clear(); keyword.clear(); address.clear(); } } } }
        AText { id: problem; visible: text !== ""; color: Theme.bad; font.pixelSize: Theme.small }
    }
}
