// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    ACard {
        width: parent.width; title: qsTr("Default for script files")
        ASettingRow { label: qsTr("From the site itself"); ASegments { value: Prefs.firstPartyScripts; options: [{ value: "allow", label: qsTr("Allow") }, { value: "block", label: qsTr("Block") }]; onPicked: v => Prefs.set("firstPartyScripts", v) } }
        ASettingRow { label: qsTr("From other sites"); note: qsTr("Blocking these is what the Shield level “Strict” does. Many pages will need exceptions."); ASegments { value: Prefs.thirdPartyScripts; options: [{ value: "allow", label: qsTr("Allow") }, { value: "block", label: qsTr("Block") }]; onPicked: v => Prefs.set("thirdPartyScripts", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("JavaScript as a whole")
        ASettingRow { label: qsTr("Run JavaScript on sites without a rule"); note: qsTr("Off also stops script inside the page itself. Turn it on again per site in the site panel."); ASwitch { Accessible.name: qsTr("JavaScript"); on: SiteRules.revision, SiteRules.exact("*", "*", "javascript") !== "block"; onFlipped: v => v ? SiteRules.remove("*", "*", "javascript") : SiteRules.set("*", "*", "javascript", "block", false) } }
    }
    ACard {
        width: parent.width; title: qsTr("Exceptions")
        AText { width: parent.width; wrapMode: Text.Wrap; elide: Text.ElideNone; color: Theme.textMuted; text: qsTr("Open a site, click the shield in the address bar, and allow or block single domains or only their scripts. Changes are temporary unless you turn on “Remember changes”.") }
        Row { spacing: Theme.gap2; AButton { text: qsTr("Rules for sites"); iconName: "sliders-horizontal"; onClicked: section.win.openPage("shield/sites") } AButton { text: qsTr("Script activity"); iconName: "activity"; onClicked: section.win.openPage("shield/log") } }
    }
}
