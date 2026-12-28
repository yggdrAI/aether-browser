// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    ACard {
        width: parent.width; title: qsTr("Protection")
        ASettingRow { label: qsTr("Level for all sites"); note: qsTr("Workspaces and single sites can differ."); ASegments { value: Prefs.shieldLevel; options: [{ value: "off", label: qsTr("Off") }, { value: "standard", label: qsTr("Standard") }, { value: "strict", label: qsTr("Strict") }]; onPicked: v => Prefs.set("shieldLevel", v) } }
        SwitchRow { label: qsTr("Hide empty spaces where ads were"); pref: "cosmeticFiltering" }
        SwitchRow { label: qsTr("Block pop-ups"); pref: "blockPopups" }
        SwitchRow { label: qsTr("Stop redirects to known ad sites"); pref: "blockRedirects" }
        SwitchRow { label: qsTr("Update filter lists automatically"); note: qsTr("Contacts the servers of the lists, by default easylist.to."); pref: "autoUpdateLists" }
    }
    Row { spacing: Theme.gap2
        AButton { text: qsTr("Filter lists"); iconName: "list-filter"; onClicked: section.win.openPage("shield/lists") }
        AButton { text: qsTr("Own rules"); iconName: "pencil"; onClicked: section.win.openPage("shield/rules") }
        AButton { text: qsTr("Statistics"); iconName: "activity"; onClicked: section.win.openPage("shield/overview") }
        AButton { text: qsTr("Reset statistics"); onClicked: { Shield.resetStatistics(); section.win.toast(qsTr("Statistics start at zero again"), "good"); } } }
}
