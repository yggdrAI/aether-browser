// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    ACard {
        width: parent.width; pad: 24
        Row { spacing: 18
            Image { source: "qrc:/aether-browser.svg"; width: 72; height: 72; sourceSize: Qt.size(144, 144) }
            Column { anchors.verticalCenter: parent.verticalCenter; spacing: 4
                AText { text: "AETHER"; font.pixelSize: Theme.heading; font.weight: Font.DemiBold; font.letterSpacing: 3 }
                AText { text: qsTr("Version %1").arg(App.version); color: Theme.textMuted } } }
        ASettingRow { label: qsTr("Chromium engine"); AText { text: qsTr("%1, security fixes up to %2").arg(App.chromiumVersion).arg(App.securityPatches); color: Theme.textMuted } }
        ASettingRow { label: "Qt"; AText { text: App.qtVersion; color: Theme.textMuted } }
        ASettingRow { label: qsTr("Graphics"); AText { text: App.graphicsApi; color: Theme.textMuted } }
        AButton { text: qsTr("Copy details"); iconName: "copy"; onClicked: { App.copyText("AETHER " + App.version + ", Chromium " + App.chromiumVersion + ", Qt " + App.qtVersion + ", " + App.graphicsApi); section.win.toast(qsTr("Copied"), "good"); } }
    }
    ACard {
        width: parent.width; title: qsTr("Updates")
        note: Updates.available ? qsTr("AETHER checks the signature of every update. It downloads the file; installing it is up to you.") : qsTr("This build has no update address. It is updated the way it was installed, the engine by your distribution.")
        SwitchRow { visible: Updates.available; label: qsTr("Look for updates once a day"); pref: "checkUpdates" }
        ASettingRow {
            visible: Updates.available
            label: [qsTr("Not checked yet"), qsTr("Checking…"), qsTr("This is the newest version"), qsTr("Version %1 is available").arg(Updates.version), qsTr("Downloading…"), qsTr("Version %1 is ready").arg(Updates.version), qsTr("The update failed")][Updates.state]
            note: Updates.problem || (Updates.file ? qsTr("Install it with: sudo pacman -U %1").arg(Updates.file) : Updates.notes)
            AButton { enabled: Updates.state !== Updates.Checking && Updates.state !== Updates.Loading; text: Updates.state === Updates.Found ? qsTr("Download") : Updates.state === Updates.Ready ? qsTr("Copy the command") : qsTr("Check now")
                onClicked: Updates.state === Updates.Found ? Updates.load() : Updates.state === Updates.Ready ? App.copyText("sudo pacman -U '" + Updates.file + "'") : Updates.check() }
        }
    }
    ACard { width: parent.width; title: qsTr("Privacy"); AText { width: parent.width; wrapMode: Text.Wrap; elide: Text.ElideNone; lineHeight: 1.3; color: Theme.textMuted; text: qsTr("AETHER sends no usage data. By itself it contacts only the servers of your filter lists and, for the names of sites, the DNS provider set under Privacy. Everything else is requested by the pages you open.") } }
    ACard { width: parent.width; title: qsTr("Built with"); AText { width: parent.width; wrapMode: Text.Wrap; elide: Text.ElideNone; lineHeight: 1.4; color: Theme.textMuted; text: qsTr("Qt and Qt WebEngine (LGPL 3), Chromium (BSD and others), Brave's adblock-rust (MPL 2.0), Lucide icons (ISC), Mozilla Readability (Apache 2.0). EasyList, EasyPrivacy, Fanboy's, AdGuard's and uBlock Origin's lists are downloaded from their authors and are not part of AETHER. AETHER itself is licensed under the Apache License 2.0. It is an independent project, not connected with or endorsed by Google, Brave, The Qt Company or Mozilla.") } }
}
