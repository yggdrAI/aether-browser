// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// Modal question. Children go between the text and the buttons.
APopup {
    id: dialog
    default property alias content: body.data
    property string title
    property string message
    property string confirmText: qsTr("OK")
    property string cancelText: qsTr("Cancel")
    property bool danger: false
    property bool canConfirm: true
    signal confirmed
    signal cancelled
    property bool answered: false
    function confirm() { if (!canConfirm) return; answered = true; close(); confirmed(); }
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 20
    width: 420
    onAboutToShow: answered = false
    onClosed: if (!answered) cancelled()
    Overlay.modal: Rectangle { color: Theme.scrim; Behavior on opacity { NumberAnimation { duration: Theme.normal } } }
    contentItem: Column {
        spacing: Theme.gap3
        AText { visible: text !== ""; width: parent.width; text: dialog.title; font.pixelSize: Theme.title; font.weight: Font.DemiBold; wrapMode: Text.Wrap; maximumLineCount: 3 }
        AText { visible: text !== ""; width: parent.width; text: dialog.message; color: Theme.textMuted; wrapMode: Text.Wrap; maximumLineCount: 14; lineHeight: 1.25 }
        Column { id: body; width: parent.width; spacing: Theme.gap2; visible: children.length > 0 }
        Row {
            anchors.right: parent.right
            topPadding: 4
            spacing: Theme.gap2
            AButton { visible: dialog.cancelText !== ""; text: dialog.cancelText; onClicked: dialog.close() }
            AButton {
                text: dialog.confirmText; enabled: dialog.canConfirm
                kind: dialog.danger ? "danger" : "primary"
                onClicked: dialog.confirm()
                Component.onCompleted: if (dialog.visible) forceActiveFocus()
            }
        }
    }
}
