// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    ACard { width: parent.width; title: qsTr("Background"); SceneOptions { width: parent.width } }
    ACard {
        width: parent.width; title: qsTr("On the page"); spacing: 8
        SwitchRow { label: qsTr("Clock"); pref: "ntpClock" }
        ASettingRow { visible: Prefs.ntpClock; label: qsTr("Hours"); ASegments { value: Prefs.ntpClockFormat; options: [{ value: "auto", label: qsTr("As the desktop") }, { value: "24", label: "24" }, { value: "12", label: "12" }]; onPicked: v => Prefs.set("ntpClockFormat", v) } }
        SwitchRow { label: qsTr("Greeting and date"); pref: "ntpGreeting" }
        SwitchRow { label: qsTr("What the Shield saved"); note: qsTr("Data and time are estimates: 35 KB and 50 ms for each blocked request."); pref: "ntpStats" }
        SwitchRow { label: qsTr("Search field"); pref: "ntpSearch" }
        SwitchRow { label: qsTr("Bookmarks or often visited sites"); pref: "ntpSites" }
        ASettingRow { visible: Prefs.ntpSites; label: qsTr("Number of sites"); ASegments { value: Prefs.ntpSitesCount; options: [6, 12, 18].map(n => ({ value: n, label: String(n) })); onPicked: v => Prefs.set("ntpSitesCount", v) } }
        SwitchRow { label: qsTr("Unread pages of the reading list"); pref: "ntpReading" }
    }
}
