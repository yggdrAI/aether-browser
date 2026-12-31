// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

Column {
    id: panel
    required property var win
    spacing: 14
    readonly property var known: [["WhatsApp", "https://web.whatsapp.com/"], ["Telegram", "https://web.telegram.org/"], ["Discord", "https://discord.com/app"], ["Messenger", "https://www.messenger.com/"], ["Instagram", "https://www.instagram.com/"], ["X", "https://x.com/"],
        ["Reddit", "https://www.reddit.com/"], ["Twitch", "https://www.twitch.tv/"], ["YouTube Music", "https://music.youtube.com/"], ["ChatGPT", "https://chatgpt.com/"], ["Claude", "https://claude.ai/"], ["Gemini", "https://gemini.google.com/"]]
    function has(url) { return Array.from(Prefs.webPanels).some(p => p.url === url); }
    function add(name, url) { Prefs.set("webPanels", Array.from(Prefs.webPanels).filter(p => p.url !== url).concat([{ name: name, url: url }])); win.dock = "web:" + url; }
    function remove(url) { Prefs.set("webPanels", Array.from(Prefs.webPanels).filter(p => p.url !== url)); }
    AText { text: qsTr("Web apps beside the page"); font.weight: Font.DemiBold; font.pixelSize: Theme.title }
    AText { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 5; color: Theme.textMuted; text: qsTr("They stay open while you browse and use the sign-ins of the workspace. Nothing is loaded before you open one.") }
    Flow {
        width: parent.width; spacing: 8
        Repeater {
            model: panel.known
            AButton { required property var modelData; readonly property bool there: panel.has(modelData[1]); height: 32; text: modelData[0]; iconName: there ? "check" : "plus"; onClicked: there ? panel.remove(modelData[1]) : panel.add(modelData[0], modelData[1]) }
        }
    }
    AField {
        id: own
        width: parent.width; placeholderText: qsTr("Another address")
        function take() { const u = String(Address.asAddress(text)); if (!/^https?:/.test(u)) { failed = true; return; } failed = false; panel.add(Theme.bareHost(u), u); clear(); }
        onAccepted: take()
    }
    AButton { text: qsTr("Add"); kind: "primary"; enabled: own.text.trim() !== ""; onClicked: own.take() }
    Repeater { // the user's own ones, to take them away again
        model: Array.from(Prefs.webPanels).filter(p => !panel.known.some(k => k[1] === p.url))
        Item {
            id: row
            required property var modelData
            width: panel.width; height: 32
            AText { width: parent.width - 40; height: parent.height; text: row.modelData.name }
            IconButton { anchors.right: parent.right; iconName: "trash-2"; tip: qsTr("Remove"); onClicked: panel.remove(row.modelData.url) }
        }
    }
}
