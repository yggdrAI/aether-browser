// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

Rectangle {
    id: panel
    required property var win
    property bool withPage: false
    readonly property bool web: /^https?:/.test(String(win.currentTab?.url)) && !!win.currentTab?.view
    color: Theme.card
    radius: 12
    border.color: Theme.line

    function send(text) {
        const question = text ?? input.text;
        if (!question.trim() || Assistant.busy) return;
        input.clear();
        if (!withPage || !web) { Assistant.ask(question); return; }
        const tab = win.currentTab;
        withPage = false;
        tab.evaluate("(document.querySelector('article,main')??document.body)?.innerText??''",
            page => Assistant.ask(question, { title: tab.title, url: String(tab.url), text: page ?? "" }));
    }
    function askAbout(text) { withPage = true; send(text); }
    onVisibleChanged: if (visible) input.forceActiveFocus()

    AText { id: head; x: 16; y: 12; text: qsTr("Assistant"); font.weight: Font.DemiBold; font.pixelSize: Theme.title }
    Row {
        anchors { right: parent.right; rightMargin: 8; top: parent.top; topMargin: 8 }
        IconButton { iconName: "trash-2"; tip: qsTr("Start over"); enabled: Assistant.messages.length > 0; onClicked: Assistant.clear() }
        IconButton { iconName: "x"; tip: qsTr("Close"); onClicked: panel.win.commands.assistant() }
    }
    Column {
        visible: !Assistant.ready
        anchors { left: parent.left; right: parent.right; margins: 20; verticalCenter: parent.verticalCenter }
        spacing: 12
        AIcon { name: "sparkles"; size: 26; color: Theme.accentText }
        AText { width: parent.width; wrapMode: Text.Wrap; color: Theme.textMuted; maximumLineCount: 8; text: qsTr("The assistant is off. Choose Claude with your own key, or a model that runs on this computer.") }
        AButton { kind: "primary"; text: qsTr("Set up"); onClicked: panel.win.openPage("settings/assistant") }
    }
    ListView {
        id: list
        visible: Assistant.ready
        anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: foot.top; margins: 12; topMargin: 14 }
        clip: true; spacing: 12
        boundsBehavior: Flickable.StopAtBounds
        model: Assistant.messages.length // rows stay while an answer grows
        onCountChanged: Qt.callLater(positionViewAtEnd)
        onContentHeightChanged: if (Assistant.busy) Qt.callLater(positionViewAtEnd)
        ScrollBar.vertical: ScrollBar { width: 6 }
        delegate: Column {
            id: turn
            required property int index
            readonly property var message: Assistant.messages[index] ?? ({})
            readonly property bool mine: message.role === "user"
            width: list.width; spacing: 4
            Rectangle {
                width: turn.mine ? Math.min(parent.width, body.implicitWidth + 24) : parent.width
                anchors.right: turn.mine ? parent.right : undefined
                height: body.implicitHeight + (turn.mine ? 16 : 0)
                radius: Theme.radius; color: turn.mine ? Theme.accentSoft : "transparent"
                TextEdit {
                    id: body
                    x: turn.mine ? 12 : 2; y: turn.mine ? 8 : 0
                    width: turn.mine ? Math.min(implicitWidth, list.width - 24) : parent.width - 4
                    text: turn.message.text || (turn.mine ? "" : "…")
                    // Markdown with remote pictures would tell their server about the answer.
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap; readOnly: true; selectByMouse: true
                    color: Theme.text; selectionColor: Theme.accent; selectedTextColor: Theme.accentInk
                    font.family: Theme.sans; font.pixelSize: Theme.body
                }
            }
            AText { visible: !!turn.message.page; anchors.right: parent.right; width: Math.min(implicitWidth, parent.width); font.pixelSize: Theme.tiny; color: Theme.textFaint; text: (turn.message.cut ? qsTr("With the beginning of “%1”") : qsTr("With “%1”")).arg(turn.message.page ?? "") }
        }
    }
    Column {
        id: foot
        visible: Assistant.ready
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 }
        spacing: 8
        AText { width: parent.width; visible: text !== ""; text: Assistant.error; color: Theme.bad; font.pixelSize: Theme.small; wrapMode: Text.Wrap; maximumLineCount: 5 }
        Flow {
            width: parent.width; spacing: 6; visible: panel.web && !Assistant.busy
            AButton { text: qsTr("Summarise"); implicitHeight: 28; onClicked: panel.askAbout(qsTr("Summarise this page in a few sentences.")) }
            AButton { text: qsTr("Key points"); implicitHeight: 28; onClicked: panel.askAbout(qsTr("List the most important points of this page.")) }
        }
        Row {
            width: parent.width; spacing: 6
            AField { id: input; width: parent.width - 40; placeholderText: qsTr("Ask something"); onAccepted: panel.send() }
            IconButton { height: 34; iconName: Assistant.busy ? "square" : "send"; tip: Assistant.busy ? qsTr("Stop") : qsTr("Send"); onClicked: Assistant.busy ? Assistant.stop() : panel.send() }
        }
        Row {
            spacing: 8; visible: panel.web
            ASwitch { on: panel.withPage; onFlipped: on => panel.withPage = on; Accessible.name: include.text }
            AText { id: include; width: foot.width - 50; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: Theme.small; color: Theme.textMuted; text: qsTr("Send this page's text with the question") }
        }
        AText { width: parent.width; font.pixelSize: Theme.tiny; color: Theme.textFaint; text: qsTr("Questions go to %1").arg(Assistant.host) }
    }
}
