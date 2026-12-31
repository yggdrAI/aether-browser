// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Controls.Basic

// items: [{text, icon?, keys?, enabled?, danger?, checked?, run}] or null for a line.
// Built when it opens, so entries always match the situation.
APopup {
    id: menu
    property var items: []
    property int at: -1
    implicitWidth: 248
    focus: true

    function show(list, x, y) {
        items = list.filter((e, i, a) => e !== undefined && (e !== null || (i > 0 && a[i - 1] !== null)));
        at = -1;
        if (x !== undefined) { menu.x = x; menu.y = y; transformOrigin = x < 0 ? Popup.TopRight : Popup.TopLeft; } // grows from what opened it
        open();
    }
    function step(d) {
        for (let n = 0; n < items.length; ++n) {
            at = (at + d + items.length) % items.length;
            if (items[at] && items[at].enabled !== false) return;
        }
    }
    function trigger(entry) { close(); if (entry && entry.enabled !== false) entry.run(); }

    contentItem: Item {
        focus: true
        implicitHeight: entries.height
        Keys.onDownPressed: menu.step(1)
        Keys.onUpPressed: menu.step(menu.at < 0 ? 0 : -1)
        Keys.onReturnPressed: if (menu.at >= 0) menu.trigger(menu.items[menu.at])
        Rectangle { // under the pointer; it glides from entry to entry
            id: mark
            readonly property Item over: menu.at >= 0 && menu.items[menu.at] && menu.items[menu.at].enabled !== false ? cells.itemAt(menu.at) : null
            property real last: 0
            property bool there: false
            onOverChanged: { there = opacity > 0.1; if (over) last = over.y; }
            y: last; width: parent.width; height: 31; radius: Theme.radiusSmall; color: Theme.hover
            opacity: over ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fast } }
            Behavior on y { enabled: mark.there; NumberAnimation { duration: Theme.fast; easing.type: Easing.OutCubic } }
        }
        Column {
        id: entries
        width: parent.width
        Repeater {
            id: cells
            model: menu.items
            Item {
                id: entry
                required property var modelData
                required property int index
                readonly property bool usable: !!modelData && modelData.enabled !== false
                width: menu.availableWidth
                height: modelData ? 31 : 9
                Rectangle { visible: !entry.modelData; width: parent.width - 12; x: 6; y: 4; height: 1; color: Theme.line }
                Rectangle {
                    visible: !!entry.modelData
                    anchors.fill: parent
                    radius: Theme.radiusSmall
                    color: "transparent"
                    opacity: entry.usable ? 1 : 0.4
                    readonly property color ink: entry.modelData?.danger ? Theme.bad : Theme.text
                    AIcon {
                        x: 9; anchors.verticalCenter: parent.verticalCenter; size: 15
                        name: entry.modelData?.checked ? "check" : entry.modelData?.icon ?? ""
                        color: entry.modelData?.checked ? Theme.accentText : entry.modelData?.danger ? Theme.bad : Theme.textMuted
                    }
                    AText {
                        x: 34; width: parent.width - x - keys.implicitWidth - 18; height: parent.height
                        text: entry.modelData?.text ?? ""; color: parent.ink
                    }
                    AText { id: keys; anchors { right: parent.right; rightMargin: 9 } height: parent.height; text: entry.modelData?.keys ?? ""; font.pixelSize: Theme.tiny; color: Theme.textFaint }
                }
                MouseArea {
                    anchors.fill: parent
                    enabled: !!entry.modelData
                    hoverEnabled: true
                    onPositionChanged: menu.at = entry.index
                    onExited: if (menu.at === entry.index) menu.at = -1
                    onClicked: if (entry.usable) menu.trigger(entry.modelData)
                }
            }
        }
        }
    }
}
