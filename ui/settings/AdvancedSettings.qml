// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    ACard {
        width: parent.width; title: qsTr("Compatibility")
        SwitchRow { label: qsTr("Identify as plain Chromium"); note: qsTr("Leaves “QtWebEngine” out of the browser's name. Avoids warnings about unsupported browsers and makes you less recognisable. Applies to newly loaded pages."); pref: "compatUserAgent" }
        SwitchRow { label: qsTr("Darken light pages"); note: qsTr("Chromium's automatic dark mode. Colours of some pages will look wrong. Pages with a dark design of their own use it anyway."); pref: "forceDarkPages" }
    }
    ACard { width: parent.width; title: qsTr("Developers"); SwitchRow { label: qsTr("Developer tools"); pref: "developerTools" } }
    ACard {
        width: parent.width; title: qsTr("Data")
        ASettingRow { label: qsTr("Everything AETHER stores is in"); note: App.dataDir; AButton { text: qsTr("Copy path"); iconName: "copy"; onClicked: { App.copyText(App.dataDir); section.win.toast(qsTr("Copied"), "good"); } } }
    }
}
