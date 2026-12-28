// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Effects

// Short messages at the lower edge. show(text, kind, action, run)
Column {
    id: toasts
    spacing: 8
    function show(text, kind, action, run) {
        while (model.count > 2) drop(0);
        actions[++serial] = run ?? null;
        model.append({ key: serial, message: text, kind: kind || "info", actionText: action || "" });
    }
    function drop(i) { delete actions[model.get(i).key]; model.remove(i); }
    function dropKey(key) { for (let i = 0; i < model.count; ++i) if (model.get(i).key === key) return drop(i); }
    property int serial: 0
    property var actions: ({})
    ListModel { id: model }
    add: Transition { NumberAnimation { properties: "opacity"; from: 0; to: 1; duration: Theme.normal } NumberAnimation { properties: "scale"; from: 0.95; to: 1; duration: Theme.normal } }
    move: Transition { NumberAnimation { property: "y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
    Repeater {
        model: model
        Item {
            id: toast
            required property int key
            required property string message
            required property string kind
            required property string actionText
            width: Math.min(560, content.implicitWidth + 28); height: Math.max(42, label.height + 22)
            anchors.horizontalCenter: parent?.horizontalCenter
            RectangularShadow { anchors.fill: bg; radius: bg.radius; blur: 24; offset.y: 6; color: Theme.shadow }
            Rectangle { id: bg; anchors.fill: parent; radius: Theme.radius + 2; color: Theme.raised; border.color: Theme.lineStrong }
            HoverHandler { id: hover }
            Timer { interval: toast.actionText ? 9000 : 5000; running: !hover.hovered; onTriggered: toasts.dropKey(toast.key) }
            Row {
                id: content
                anchors.verticalCenter: parent.verticalCenter
                x: 14; spacing: 10
                AIcon { name: toast.kind === "warning" ? "triangle-alert" : toast.kind === "good" ? "circle-check" : "info"; color: toast.kind === "warning" ? Theme.warning : toast.kind === "good" ? Theme.good : Theme.accentText; anchors.verticalCenter: parent.verticalCenter }
                AText { id: label; text: toast.message; width: Math.min(implicitWidth, toast.actionText ? 370 : 460); wrapMode: Text.Wrap; maximumLineCount: 4; anchors.verticalCenter: parent.verticalCenter }
                AButton { visible: toast.actionText !== ""; text: toast.actionText; height: 28; anchors.verticalCenter: parent.verticalCenter; onClicked: { const run = toasts.actions[toast.key]; toasts.dropKey(toast.key); run(); } }
            }
        }
    }
}
