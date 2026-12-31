// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

// Buttons in the order the user drags them into. pool: [{id, label, icon}]
Column {
    id: picker
    required property string pref
    required property var pool
    readonly property var chosen: Prefs[pref]
    width: parent?.width ?? 0
    spacing: Theme.gap2
    function put(list) { Prefs.set(pref, list); }
    function entry(id) { return pool.find(p => p.id === id); }

    component Chip: Rectangle {
        id: chip
        property var item
        property bool inUse
        signal toggled
        width: Math.min(name.implicitWidth + 64, picker.width); height: 32; radius: Theme.radius
        color: inUse ? Theme.accentSoft : Theme.field
        border.color: activeFocus ? Theme.accent : inUse ? Theme.accentLine : Theme.line
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: (inUse ? qsTr("Remove %1") : qsTr("Add %1")).arg(item?.label ?? "")
        AIcon { x: 10; anchors.verticalCenter: parent.verticalCenter; name: chip.item?.icon ?? ""; size: 14 }
        AText { id: name; x: 32; width: parent.width - 62; height: parent.height; text: chip.item?.label ?? ""; font.pixelSize: Theme.small }
        IconButton { anchors { right: parent.right; rightMargin: 3; verticalCenter: parent.verticalCenter } width: 24; height: 24; iconSize: 13; focusPolicy: Qt.NoFocus; iconName: chip.inUse ? "x" : "plus"; tip: chip.Accessible.name; onClicked: chip.toggled() }
        Keys.onSpacePressed: toggled()
        Keys.onReturnPressed: toggled()
    }
    Flow {
        id: used
        width: parent.width; spacing: 6
        move: Transition { NumberAnimation { properties: "x,y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        Repeater {
            id: chips
            model: picker.chosen
            DropArea {
                id: slot
                required property string modelData
                required property int index
                width: chip.width; height: chip.height
                function shift(to) {
                    const list = Array.from(picker.chosen);
                    if (to < 0 || to >= list.length) return;
                    list.splice(to, 0, list.splice(index, 1)[0]);
                    picker.put(list);
                }
                onDropped: drop => { if (drop.source.index !== index) drop.source.shift(index); }
                Rectangle { visible: slot.containsDrag; width: 2; height: parent.height; x: -4; radius: 1; color: Theme.accent }
                Chip {
                    id: chip
                    item: picker.entry(slot.modelData); inUse: true
                    onToggled: picker.put(picker.chosen.filter(i => i !== slot.modelData))
                    Drag.active: grab.active; Drag.source: slot; Drag.hotSpot { x: width / 2; y: height / 2 }
                    opacity: grab.active ? 0.8 : 1
                    z: grab.active ? 5 : 0
                    DragHandler { id: grab; onActiveChanged: if (!active) { chip.Drag.drop(); chip.x = 0; chip.y = 0; } }
                    HoverHandler { cursorShape: Qt.OpenHandCursor }
                    Keys.onPressed: e => { if (e.modifiers & Qt.AltModifier && (e.key === Qt.Key_Left || e.key === Qt.Key_Right)) { slot.shift(slot.index + (e.key === Qt.Key_Left ? -1 : 1)); e.accepted = true; } }
                }
            }
        }
    }
    AText { width: parent.width; visible: rest.count > 0; text: qsTr("Available"); font.pixelSize: Theme.small; color: Theme.textFaint; topPadding: 4 }
    Flow {
        width: parent.width; spacing: 6
        Repeater {
            id: rest
            model: picker.pool.filter(p => !picker.chosen.includes(p.id))
            Chip { required property var modelData; item: modelData; inUse: false; onToggled: picker.put(Array.from(picker.chosen).concat([modelData.id])) }
        }
    }
}
