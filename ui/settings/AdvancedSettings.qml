// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Dialogs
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
        ASettingRow {
            label: qsTr("Your set-up as a file"); note: qsTr("All changed settings, to use on another computer. Without names, folders and passwords.")
            Flow { spacing: 8
                AButton { text: qsTr("Save"); iconName: "upload"; onClicked: keep.open() }
                AButton { text: qsTr("Load"); iconName: "download"; onClicked: take.open() }
            }
        }
        FileDialog { id: keep; fileMode: FileDialog.SaveFile; defaultSuffix: "json"; nameFilters: [qsTr("Settings (*.json)")]; onAccepted: section.win.toast(Prefs.saveTo(selectedFile) ? qsTr("Settings saved") : qsTr("The file could not be written"), "info") }
        FileDialog { id: take; nameFilters: [qsTr("Settings (*.json)")]; onAccepted: { sure.file = selectedFile; sure.open(); } }
        ADialog { id: sure; property url file; title: qsTr("Replace all settings?"); message: qsTr("Every setting takes the value from the file, or its default if the file does not name it. Load only files you trust: they can also change privacy settings."); confirmText: qsTr("Replace"); danger: true
            onConfirmed: { const n = Prefs.loadFrom(file); section.win.toast(n < 0 ? qsTr("This is not a settings file") : qsTr("%1 settings loaded").arg(n), n < 0 ? "warning" : "good"); } }
    }
}
