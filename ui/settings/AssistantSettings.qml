// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    readonly property string provider: Prefs.assistantProvider
    property bool hasKey: false
    function look() { if (provider) Vault.hasKey(provider, yes => { if (section) section.hasKey = yes; }); else hasKey = false; }
    onProviderChanged: look()
    Component.onCompleted: look()
    ACard {
        width: parent.width; title: qsTr("Assistant"); note: qsTr("Answers questions in a side panel. It is off until you choose a service. The text of a page is only sent when you ask for it, and never on its own.")
        ASettingRow { label: qsTr("Service"); ASelect { implicitWidth: 260; value: section.provider; options: [{ value: "", label: qsTr("Off") }, { value: "anthropic", label: qsTr("Claude, with your own key") }, { value: "openai", label: qsTr("Own or compatible server") }]; onPicked: v => Prefs.set("assistantProvider", v) } }
        ASettingRow { visible: section.provider === "openai"; label: qsTr("Server address"); note: Assistant.addressProblem(address.text) || qsTr("Any server with the OpenAI protocol, for example Ollama on this computer.")
            AField { id: address; implicitWidth: 300; text: Prefs.assistantUrl; failed: Assistant.addressProblem(text) !== ""; onEditingFinished: if (!failed) Prefs.set("assistantUrl", text.trim()) } }
        ASettingRow { visible: section.provider !== ""; label: qsTr("Model"); note: section.provider === "anthropic" ? qsTr("Empty means Claude Opus 5.6. Anthropic keeps requests to it for 30 days.") : qsTr("Its name on the server, for example llama3.2.")
            AField { implicitWidth: 220; text: Prefs.assistantModel; placeholderText: section.provider === "anthropic" ? "claude-opus-5-6" : ""; onEditingFinished: Prefs.set("assistantModel", text.trim()) } }
        ASettingRow {
            visible: section.provider !== "" && Vault.available
            label: qsTr("Key"); note: section.hasKey ? qsTr("Saved in the secret store of your desktop.") : section.provider === "anthropic" ? qsTr("From platform.claude.com. Use is billed to that account.") : qsTr("Only if the server asks for one.")
            Row {
                spacing: 8
                AField { id: key; width: 200; echoMode: TextInput.Password; placeholderText: section.hasKey ? "••••••••" : "" }
                AButton { text: qsTr("Save"); enabled: key.text !== ""; onClicked: { Vault.saveKey(section.provider, key.text.trim(), error => { section.win.toast(error ? qsTr("The key was not saved: %1").arg(error) : qsTr("Key saved"), error ? "warning" : "good"); section.look(); }); key.clear(); } }
                IconButton { visible: section.hasKey; height: 34; iconName: "trash-2"; tip: qsTr("Delete the key"); onClicked: { Vault.saveKey(section.provider, "", () => {}); section.hasKey = false; } }
            }
        }
    }
}
