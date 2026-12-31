// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    property var logins: []
    property bool asked: false
    function load() { Vault.logins("", list => { if (section) { section.logins = list; section.asked = true; } }); }
    Component.onCompleted: if (Vault.available) load()
    Connections { target: Vault; function onChanged() { section.load(); } }
    ACard {
        width: parent.width; title: qsTr("Passwords"); note: Vault.available ? qsTr("Kept in the secret store of your desktop, such as KWallet or GNOME Keyring, never in a file of AETHER. A key in the address bar fills them in when you ask.") : qsTr("This build has no support for the secret store of the desktop, so AETHER keeps no passwords.")
        SwitchRow { visible: Vault.available; label: qsTr("Offer to save passwords"); note: qsTr("Never in private windows."); pref: "savePasswords" }
    }
    ACard {
        visible: Vault.available
        width: parent.width; title: qsTr("Saved logins")
        AText { visible: section.asked && !section.logins.length; text: qsTr("None yet"); color: Theme.textFaint }
        Repeater {
            model: section.logins
            ASettingRow {
                id: login
                required property var modelData
                label: Theme.bareHost(modelData.origin); note: modelData.user || qsTr("Without a user name")
                Row {
                    IconButton { iconName: "copy"; tip: qsTr("Copy the password"); onClicked: Vault.password(login.modelData.origin, login.modelData.user, text => { App.copyText(text); section.win.toast(qsTr("Password copied"), "good"); }) }
                    IconButton { iconName: "trash-2"; tip: qsTr("Delete"); onClicked: { sure.login = login.modelData; sure.open(); } }
                }
            }
        }
    }
    ACard {
        id: mine
        property var details: ({})
        visible: Vault.available
        width: parent.width; title: qsTr("My details"); note: qsTr("Also kept in the secret store. Right-click a field of a form and choose “Fill in my details”. Only fields you can see are filled.")
        Component.onCompleted: if (Vault.available) Vault.details(d => { if (mine) mine.details = d; })
        Repeater {
            model: [["name", qsTr("Full name")], ["firstName", qsTr("First name")], ["lastName", qsTr("Last name")], ["email", qsTr("E-mail")], ["phone", qsTr("Phone")], ["company", qsTr("Company")],
                ["street", qsTr("Street")], ["postcode", qsTr("Postcode")], ["city", qsTr("City")], ["region", qsTr("State or region")], ["country", qsTr("Country")]]
            ASettingRow {
                id: detail
                required property var modelData
                label: modelData[1]
                AField { implicitWidth: 260; Accessible.name: detail.label; text: mine.details[detail.modelData[0]] ?? ""
                    onEditingFinished: { const d = Object.assign({}, mine.details); if ((d[detail.modelData[0]] ?? "") === text.trim()) return; d[detail.modelData[0]] = text.trim(); mine.details = d; Vault.saveDetails(d, error => { if (error) section.win.toast(error, "warning"); }); } }
            }
        }
    }
    ACard {
        visible: Prefs.neverSavePasswords.length > 0
        width: parent.width; title: qsTr("Never saved for")
        Repeater {
            model: Prefs.neverSavePasswords
            ASettingRow { id: never; required property string modelData; label: Theme.bareHost(modelData); IconButton { iconName: "x"; tip: qsTr("Ask again"); onClicked: Prefs.set("neverSavePasswords", Prefs.neverSavePasswords.filter(o => o !== never.modelData)) } }
        }
    }
    ADialog { id: sure; property var login; danger: true; title: qsTr("Delete this login?"); message: login ? qsTr("The password of %1 for %2 cannot be brought back.").arg(login.user || "–").arg(Theme.bareHost(login.origin)) : ""; confirmText: qsTr("Delete"); onConfirmed: Vault.remove(login.origin, login.user) }
}
