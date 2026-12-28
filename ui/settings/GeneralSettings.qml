// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    property bool isDefault: App.isDefaultBrowser()
    ACard {
        width: parent.width; title: qsTr("Start")
        ASettingRow { label: qsTr("When AETHER starts"); ASelect { width: 230; value: Prefs.startup; options: [{ value: "restore", label: qsTr("Open the last tabs again") }, { value: "newtab", label: qsTr("Open an empty tab") }, { value: "home", label: qsTr("Open the home page") }]; onPicked: v => Prefs.set("startup", v) } }
        ASettingRow { label: qsTr("Home page"); note: qsTr("Also opens in new tabs."); AField { width: 300; text: Prefs.homePage; failed: String(Address.asAddress(text)) === ""; onEditingFinished: if (!failed) Prefs.set("homePage", text) } }
        SwitchRow { label: qsTr("Load restored tabs only when opened"); note: qsTr("Starts faster and uses less memory."); pref: "lazyRestore" }
    }
    ACard {
        width: parent.width; title: qsTr("Pages")
        ASettingRow { label: qsTr("Default zoom"); ASelect { value: Prefs.defaultZoom; options: [0.8, 0.9, 1.0, 1.1, 1.25, 1.5, 1.75, 2.0].map(z => ({ value: z, label: Math.round(z * 100) + " %" })); onPicked: v => Prefs.set("defaultZoom", v) } }
        ASettingRow { label: qsTr("Your name"); note: qsTr("For the greeting on new tabs. Stays on this computer."); AField { width: 200; text: Prefs.userName; onEditingFinished: Prefs.set("userName", text) } }
    }
    ACard {
        id: imports
        property var sources: Importer.sources()
        width: parent.width; title: qsTr("Import from another browser"); note: sources.length ? qsTr("Copies bookmarks and history into the current workspace. The other browser is not changed. Passwords are not included.") : qsTr("No other browser was found on this computer.")
        Repeater {
            model: imports.sources
            ASettingRow {
                id: other
                required property var modelData
                label: modelData.name
                function take(marks, visits) {
                    const r = Importer.run(modelData.id, section.win.tabs.workspace, marks, visits);
                    section.win.toast(r.error || qsTr("%1 new bookmarks, %2 new pages in the history").arg(r.bookmarks ?? 0).arg(r.history ?? 0), r.error ? "warning" : "good");
                }
                Row { spacing: 6
                    AButton { text: qsTr("Bookmarks"); onClicked: other.take(true, false) }
                    AButton { text: qsTr("History"); onClicked: other.take(false, true) }
                    AButton { text: qsTr("Both"); kind: "primary"; onClicked: other.take(true, true) } }
            }
        }
    }
    ACard {
        width: parent.width; title: qsTr("Translation")
        ASettingRow { label: qsTr("Translate pages into"); note: qsTr("Uses Google Translate, which learns the address of the page.")
            ASelect { value: Prefs.translateTo; options: [{ value: "", label: qsTr("Language of the desktop") }].concat(["en", "de", "fr", "es", "it", "pt", "nl", "pl", "tr", "ru", "ar", "hi", "ja", "ko", "zh-CN"].map(l => ({ value: l, label: Qt.locale(l.replace("-", "_")).nativeLanguageName || l }))); onPicked: v => Prefs.set("translateTo", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("Default browser")
        ASettingRow {
            label: section.isDefault ? qsTr("AETHER opens links from other programs") : qsTr("Another browser opens links from other programs")
            AButton { visible: !section.isDefault; text: qsTr("Make default"); onClicked: { App.makeDefaultBrowser(); check.restart(); } }
        }
        Timer { id: check; interval: 1500; onTriggered: { section.isDefault = App.isDefaultBrowser(); if (!section.isDefault) section.win.toast(qsTr("The desktop did not accept the change. AETHER has to be installed first."), "warning"); } }
    }
}
