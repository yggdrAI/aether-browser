// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    property real cache: Profiles.cacheSize()
    ACard {
        width: parent.width; title: qsTr("Background tabs"); note: qsTr("Never touched: the tab in use, tabs that play sound, record, download, contain typed text, or that you keep awake.")
        SwitchRow { label: qsTr("Suspend unused tabs"); pref: "suspendEnabled" }
        ASettingRow { label: qsTr("Pause after"); note: qsTr("The page stops using the processor and continues at once when opened."); ASelect { enabled: Prefs.suspendEnabled; value: Prefs.freezeMinutes; options: [1, 5, 10, 30].map(m => ({ value: m, label: qsTr("%n minute(s)", "", m).replace("(s)", m > 1 ? "s" : "") })); onPicked: v => Prefs.set("freezeMinutes", v) } }
        ASettingRow { label: qsTr("Sleep after"); note: qsTr("Frees the memory. The page loads again when opened."); ASelect { enabled: Prefs.suspendEnabled; value: Prefs.suspendMinutes; options: [10, 30, 60, 180, 720].map(m => ({ value: m, label: m < 60 ? m + qsTr(" minutes") : m / 60 + (m === 60 ? qsTr(" hour") : qsTr(" hours")) })); onPicked: v => Prefs.set("suspendMinutes", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("Cache")
        ASettingRow { label: qsTr("Largest size per profile"); ASelect { value: Prefs.cacheMb; options: [64, 160, 320, 640, 1280].map(m => ({ value: m, label: m + " MB" })); onPicked: v => Prefs.set("cacheMb", v) } }
        ASettingRow { label: qsTr("In use now: %1").arg(Theme.bytes(section.cache)); AButton { text: qsTr("Empty"); onClicked: { Profiles.clearCache(); after.restart(); } } }
        Timer { id: after; interval: 1200; onTriggered: { section.cache = Profiles.cacheSize(); section.win.toast(qsTr("Cache emptied"), "good"); } }
    }
    ACard {
        width: parent.width; title: qsTr("Connections")
        SwitchRow { label: qsTr("Load links ahead"); note: qsTr("Fetches a page of the same site when the pointer rests on its link, so that it opens at once. Links with a query and links that seem to do something are left alone. Applies to newly loaded pages."); pref: "loadAhead" }
        SwitchRow { label: qsTr("Stop videos from starting by themselves"); note: qsTr("Sound and video wait for a click."); pref: "blockAutoplay" }
        ASettingRow {
            label: qsTr("HTTP/3"); note: qsTr("Connects faster where a site offers it. Switch it off if pages hang in a network that blocks it. Changes need a restart.")
            ASwitch { Accessible.name: qsTr("HTTP/3"); on: App.http3; onFlipped: v => App.http3 = v }
        }
    }
    ACard {
        width: parent.width; title: qsTr("Graphics")
        ASettingRow {
            label: qsTr("Hardware acceleration"); note: (App.safeGraphics ? qsTr("Off in this session. ") : qsTr("In use: %1, on the graphics card the desktop chose. ").arg(App.graphicsApi)) + qsTr("Changes need a restart. If AETHER fails to start twice in a row, it starts once without.")
            ASwitch { Accessible.name: qsTr("Hardware acceleration"); on: App.hardwareAcceleration; onFlipped: v => App.hardwareAcceleration = v }
        }
        AButton { visible: App.hardwareAcceleration === App.safeGraphics; text: qsTr("Restart now"); iconName: "rotate-cw"; onClicked: App.restart() }
        SwitchRow { label: qsTr("Smooth scrolling"); pref: "smoothScrolling" }
    }
    AButton { text: qsTr("Live measurements"); iconName: "activity"; onClicked: section.win.openPage("performance") }
}
