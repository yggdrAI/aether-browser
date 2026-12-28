// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Dialogs
import Aether.Core
import Aether.UI

SettingsSection {
    ACard {
        width: parent.width; title: qsTr("Downloads")
        ASettingRow { label: qsTr("Folder"); note: Prefs.downloadDir; AButton { text: qsTr("Change"); iconName: "folder"; onClicked: dialog.open() } }
        SwitchRow { label: qsTr("Ask before keeping risky files"); note: qsTr("Programs, scripts and files from unencrypted connections stay locked under another name until you confirm them. This looks at the kind of file, it is not a virus scan."); pref: "warnUnsafeDownloads" }
        SwitchRow { label: qsTr("Notify when finished"); note: qsTr("Only while AETHER is in the background."); pref: "notifyDownloads" }
    }
    FolderDialog { id: dialog; currentFolder: "file://" + Prefs.downloadDir; onAccepted: Prefs.set("downloadDir", App.localPath(selectedFolder)) }
}
