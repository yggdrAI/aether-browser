// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    property var sources: Importer.sources()
    property string busy
    property var results: ({})
    readonly property string profile: win?.isPrivate ? "default" : win?.profileName ?? "default"
    function told(r) {
        const out = [];
        if (r.bookmarks) out.push(qsTr("%1 bookmarks").arg(r.bookmarks));
        if (r.history) out.push(qsTr("%1 pages of history").arg(r.history));
        if (r.passwords) out.push(qsTr("%1 passwords").arg(r.passwords));
        if (r.cookies) out.push(qsTr("%1 cookies").arg(r.cookies));
        let text = out.length ? qsTr("Imported: %1.").arg(out.join(", ")) : qsTr("There was nothing new.");
        if (r.kept) text += " " + qsTr("%1 passwords were already here and stayed as they are.").arg(r.kept);
        if (r.failed) text += " " + qsTr("%1 passwords could not be stored.").arg(r.failed);
        if (r.unreadable) text += " " + qsTr("%1 entries could not be unlocked.").arg(r.unreadable);
        return r.error ? r.error + " " + (out.length ? text : "") : text;
    }
    ACard {
        width: parent.width; title: qsTr("From a browser on this computer"); note: section.sources.length ? qsTr("Everything is copied; the other browser is not changed and can stay open. Bookmarks and history go into the current workspace.") : qsTr("No other browser was found on this computer.")
        Repeater {
            model: section.sources
            Rectangle {
                id: source
                required property var modelData
                readonly property string result: section.results[modelData.id] ?? ""
                property var want: ({ bookmarks: true, history: true, passwords: modelData.passwords, cookies: false })
                width: parent.width; height: inner.height + 28; radius: Theme.radius; color: Theme.field; border.color: Theme.line
                Column {
                    id: inner
                    x: 16; y: 14; width: parent.width - 32; spacing: 12
                    Item { width: parent.width; height: 34
                        AText { height: parent.height; width: parent.width - go.width - 12; text: source.modelData.name; font.weight: Font.DemiBold; font.pixelSize: Theme.title }
                        AButton { id: go; anchors.right: parent.right; kind: "primary"; height: 34; enabled: section.busy === "" && Object.values(source.want).some(Boolean); text: section.busy === source.modelData.id ? qsTr("Importing …") : qsTr("Import")
                            onClicked: { section.busy = source.modelData.id; Importer.take(source.modelData.id, source.want, section.win.tabs.workspace, section.profile, r => { if (!section) return; section.busy = ""; section.results = Object.assign({}, section.results, { [source.modelData.id]: section.told(r) }); }); } }
                    }
                    Flow {
                        width: parent.width; spacing: 8
                        Repeater {
                            model: [["bookmarks", qsTr("Bookmarks"), true], ["history", qsTr("History"), true], ["passwords", qsTr("Passwords"), source.modelData.passwords && Vault.available], ["cookies", qsTr("Sign-ins (cookies)"), source.modelData.cookies]].filter(k => k[2])
                            AButton { required property var modelData; readonly property bool on: source.want[modelData[0]]; height: 32; text: modelData[1]; iconName: on ? "check" : "plus"; opacity: on ? 1 : 0.65; onClicked: source.want = Object.assign({}, source.want, { [modelData[0]]: !on }) }
                        }
                    }
                    AText { visible: source.modelData.firefox; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 3; font.pixelSize: Theme.small; color: Theme.textFaint; text: qsTr("Its passwords come over as a file: open about:logins there, choose “Export passwords” in the menu, then use the card below.") }
                    AText { visible: source.want.cookies; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 4; font.pixelSize: Theme.small; color: Theme.textFaint; text: qsTr("With its cookies you stay signed in on many sites. Some, such as Google, notice another browser and ask again.") }
                    AText { visible: text !== ""; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 5; text: source.result; color: Theme.accentText }
                }
            }
        }
    }
    ACard {
        id: file
        property string result
        width: parent.width; title: qsTr("Passwords from a file"); note: qsTr("The CSV file that Chrome, Firefox, Safari, Bitwarden, 1Password and others export. It holds your passwords in plain text, so delete it afterwards.")
        ASettingRow { label: qsTr("CSV file"); note: file.result; AButton { text: qsTr("Choose"); iconName: "folder-open"; enabled: Vault.available; onClicked: open.open() } }
        AText { visible: !Vault.available; width: parent.width; wrapMode: Text.Wrap; color: Theme.warning; text: qsTr("There is no password store on this desktop, so AETHER cannot keep passwords.") }
        FileDialog { id: open; nameFilters: [qsTr("CSV files (*.csv)")]; onAccepted: Importer.passwordsFromFile(selectedFile, r => { if (file) file.result = section.told(r); }) }
    }
}
