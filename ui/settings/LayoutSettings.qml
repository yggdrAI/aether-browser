// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    readonly property var pool: Shortcuts.list().filter(c => !["nextTab", "previousTab", "lastTab", "address", "quit", "closeTab", "nextPane"].includes(c.action)).map(c => ({ id: c.action, label: c.label, icon: win?.icons[c.action] ?? "command" }))
    // Arrangements to start from; everything in them can be changed below.
    readonly property var plans: [
        { name: qsTr("Classic"), tabLayout: "top", sidebarCollapsed: false, bookmarksBar: "newtab", addressWidth: "centered", density: "normal" },
        { name: qsTr("Vertical tabs"), tabLayout: "side", sidebarCollapsed: false, bookmarksBar: "never", addressWidth: "centered", density: "normal" },
        { name: qsTr("Minimal"), tabLayout: "top", sidebarCollapsed: true, bookmarksBar: "never", addressWidth: "wide", density: "compact" }]
    ACard {
        width: parent.width; title: qsTr("Arrangement")
        Flow {
            width: parent.width; spacing: 12
            Repeater {
                model: section.plans
                AbstractButton {
                    id: plan
                    required property var modelData
                    readonly property bool above: modelData.tabLayout === "top"
                    readonly property bool on: Object.keys(modelData).every(k => k === "name" || Prefs[k] === modelData[k])
                    width: Math.floor((parent.width + 12) / 3) - 12; height: 122; hoverEnabled: true
                    Accessible.role: Accessible.RadioButton; Accessible.name: modelData.name; Accessible.checked: on
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    onClicked: { for (const k in modelData) if (k !== "name") Prefs.set(k, modelData[k]); }
                    background: null
                    component Bit: Rectangle { radius: 2; color: Theme.pressed }
                    contentItem: Item {
                        Rectangle {
                            id: face
                            width: parent.width; height: 90; radius: Theme.radius; color: Theme.field; border { width: plan.on ? 2 : 1; color: plan.on ? Theme.accent : plan.hovered ? Theme.lineStrong : Theme.line }
                            readonly property real side: plan.modelData.sidebarCollapsed ? 8 : plan.above ? 20 : face.width * 0.27
                            Row { visible: plan.above; x: 8; y: 7; spacing: 4; Repeater { model: 3; Bit { required property int index; width: face.width * 0.17; height: 7; color: index ? Theme.pressed : Theme.accent } } }
                            Bit { x: plan.above ? face.width * 0.2 : face.side + 8; y: plan.above ? 19 : 8; width: face.width * (plan.modelData.addressWidth === "wide" ? 0.72 : plan.above ? 0.6 : 0.5); height: 7 }
                            Column { visible: !plan.modelData.sidebarCollapsed; x: 8; y: plan.above ? 34 : 9; spacing: 5; Repeater { model: plan.above ? 4 : 6; Bit { required property int index; width: plan.above ? 7 : face.side - 8; height: 7; color: !plan.above && index === 1 ? Theme.accent : Theme.pressed } } }
                            Rectangle { x: face.side; y: plan.above ? 32 : 21; width: parent.width - x - 7; height: parent.height - y - 7; radius: 5; color: Theme.page; border.color: Theme.line }
                        }
                        AText { x: 4; y: 97; width: parent.width - 24; text: plan.modelData.name; font.pixelSize: Theme.small; color: plan.on ? Theme.text : Theme.textMuted; font.weight: plan.on ? Font.DemiBold : Font.Normal }
                        AIcon { visible: plan.on; anchors.right: parent.right; y: 98; name: "check"; size: 14; color: Theme.accentText }
                    }
                    AFocusRing { target: plan }
                }
            }
        }
        ASettingRow { label: qsTr("Place of the tabs"); ASegments { value: Prefs.tabLayout; options: [{ value: "top", label: qsTr("On top"), icon: "panel-top" }, { value: "side", label: qsTr("Sidebar"), icon: "panel-left" }]; onPicked: v => Prefs.set("tabLayout", v) } }
        ASettingRow { label: qsTr("Spacing"); ASegments { value: Prefs.density; options: [{ value: "compact", label: qsTr("Compact") }, { value: "normal", label: qsTr("Normal") }, { value: "roomy", label: qsTr("Roomy") }]; onPicked: v => Prefs.set("density", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("Bars")
        ASettingRow { label: qsTr("Bookmarks bar"); ASegments { value: Prefs.bookmarksBar; options: [{ value: "always", label: qsTr("Always") }, { value: "newtab", label: qsTr("On new tabs") }, { value: "never", label: qsTr("Never") }]; onPicked: v => Prefs.set("bookmarksBar", v) } }
        ASettingRow { label: qsTr("Address bar"); ASegments { value: Prefs.addressWidth; options: [{ value: "centered", label: qsTr("Centred") }, { value: "wide", label: qsTr("Full width") }]; onPicked: v => Prefs.set("addressWidth", v) } }
        ASettingRow { label: qsTr("Side of the sidebar"); ASegments { value: Prefs.sidebarSide; options: [{ value: "left", label: qsTr("Left") }, { value: "right", label: qsTr("Right") }]; onPicked: v => Prefs.set("sidebarSide", v) } }
        SwitchRow { label: Prefs.tabLayout === "top" ? qsTr("Hide the sidebar") : qsTr("Slim sidebar"); note: Prefs.tabLayout === "top" ? qsTr("Its button stays in the toolbar.") : qsTr("Shows icons only."); pref: "sidebarCollapsed" }
    }
    ACard {
        width: parent.width; title: qsTr("Tabs")
        ASettingRow { visible: Prefs.tabLayout === "top"; label: qsTr("Widest tab"); note: qsTr("%1 points").arg(Prefs.tabWidth); ASlider { from: 120; to: 320; value: Prefs.tabWidth; Accessible.name: qsTr("Widest tab"); onMoved: Prefs.set("tabWidth", Math.round(value)) } }
        SwitchRow { label: qsTr("Preview of tabs"); note: qsTr("A small picture when the pointer rests on a tab. Pictures stay in memory and go with the tab."); pref: "tabPreviews" }
        SwitchRow { label: qsTr("Show memory and processor use"); note: qsTr("Measured every five seconds while the window is active."); pref: "showResourceChip" }
    }
    ACard {
        width: parent.width; title: qsTr("Toolbar buttons"); note: qsTr("Drag to change the order, or use Alt with the arrow keys.")
        ItemPicker { pref: "toolbarItems"; pool: section.pool }
    }
    ACard {
        width: parent.width; title: qsTr("Sidebar buttons"); note: qsTr("Drag to change the order, or use Alt with the arrow keys.")
        ItemPicker { pref: "sidebarItems"; pool: section.pool }
    }
    ACard {
        width: parent.width; title: qsTr("Menu of a page"); note: qsTr("What a right click on a page offers. The basic entries always stay.")
        Flow {
            width: parent.width; spacing: 6
            Repeater {
                model: section.win?.menuChoices ?? []
                AButton {
                    id: choice
                    required property var modelData
                    readonly property bool hidden: Prefs.hiddenMenuItems.includes(modelData.id)
                    text: modelData.label; iconName: modelData.icon; opacity: hidden ? 0.45 : 1; implicitHeight: 32
                    Accessible.role: Accessible.CheckBox; Accessible.checked: !hidden
                    onClicked: Prefs.set("hiddenMenuItems", hidden ? Prefs.hiddenMenuItems.filter(i => i !== modelData.id) : Array.from(Prefs.hiddenMenuItems).concat([modelData.id]))
                }
            }
        }
    }
}
