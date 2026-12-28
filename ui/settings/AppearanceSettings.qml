// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    readonly property var pool: Shortcuts.list().filter(c => !["nextTab", "previousTab", "lastTab", "address", "quit", "closeTab", "nextPane"].includes(c.action)).map(c => ({ id: c.action, label: c.label, icon: win?.icons[c.action] ?? "command" }))
    ACard {
        width: parent.width; title: qsTr("Theme")
        ASettingRow { label: qsTr("Colours"); ASegments { value: Prefs.theme; options: [{ value: "dark", label: qsTr("Dark"), icon: "moon" }, { value: "light", label: qsTr("Light"), icon: "sun" }]; onPicked: v => Prefs.set("theme", v) } }
        ASettingRow {
            label: qsTr("Accent"); note: Prefs.workspaceAccents ? qsTr("Used where a workspace has no accent of its own, and for new workspaces.") : ""
            Row { spacing: 8
                Repeater { model: Theme.accents
                    Rectangle { required property string modelData; width: 26; height: 26; radius: 13; color: modelData; border { width: Prefs.accent === modelData ? 3 : 0; color: Theme.text }
                        TapHandler { onTapped: Prefs.set("accent", modelData) } HoverHandler { cursorShape: Qt.PointingHandCursor } } }
                AField { width: 92; height: 28; text: Prefs.accent; failed: !acceptableInput; validator: RegularExpressionValidator { regularExpression: /#[0-9a-fA-F]{6}/ } onEditingFinished: Prefs.set("accent", text) }
            }
        }
        ASettingRow {
            visible: Theme.dark; label: qsTr("Background"); note: qsTr("All dark surfaces follow this tone.")
            Row { spacing: 8
                Repeater { model: Theme.surfaces
                    Rectangle { id: tone; required property var modelData; width: 26; height: 26; radius: 8; color: modelData.color; border { width: Prefs.surfaceColor === modelData.color ? 3 : 1; color: Prefs.surfaceColor === modelData.color ? Theme.accent : Theme.lineStrong }
                        TapHandler { onTapped: Prefs.set("surfaceColor", tone.modelData.color) } HoverHandler { id: over; cursorShape: Qt.PointingHandCursor } ATooltip { visible: over.hovered; text: tone.modelData.name } } }
                AField { width: 92; height: 28; text: Prefs.surfaceColor; failed: !acceptableInput; validator: RegularExpressionValidator { regularExpression: /#[0-3][0-9a-fA-F][0-3][0-9a-fA-F][0-3][0-9a-fA-F]/ } onEditingFinished: Prefs.set("surfaceColor", text) }
            }
        }
        ASettingRow { label: qsTr("Corners"); ASegments { value: Prefs.corners; options: [{ value: "square", label: qsTr("Square") }, { value: "soft", label: qsTr("Soft") }, { value: "round", label: qsTr("Round") }]; onPicked: v => Prefs.set("corners", v) } }
        SwitchRow { label: qsTr("Workspaces bring their own accent"); pref: "workspaceAccents" }
    }
    ACard {
        width: parent.width; title: qsTr("Effects")
        SwitchRow { label: qsTr("Translucent window"); note: qsTr("Lets the desktop shine through the sidebar and toolbar. Blur comes from the compositor."); pref: "translucent" }
        ASettingRow { visible: Prefs.translucent; label: qsTr("Strength of the glass"); note: qsTr("%1 % of the desktop shows through").arg(Math.round(100 - Prefs.glassOpacity * 100)); ASlider { from: 0; to: 0.5; value: 1 - Prefs.glassOpacity; Accessible.name: qsTr("Strength of the glass"); onMoved: Prefs.set("glassOpacity", 1 - value) } }
        SwitchRow { label: qsTr("Animations"); pref: "animations" }
    }
    ACard {
        width: parent.width; title: qsTr("Tabs")
        ASettingRow { label: qsTr("Place of the tabs"); note: Prefs.tabLayout === "top" ? qsTr("The sidebar shrinks to a slim rail.") : ""; ASegments { value: Prefs.tabLayout; options: [{ value: "side", label: qsTr("Sidebar"), icon: "panel-left" }, { value: "top", label: qsTr("On top"), icon: "panel-top" }]; onPicked: v => Prefs.set("tabLayout", v) } }
        SwitchRow { label: qsTr("Slim sidebar"); note: Prefs.tabLayout === "top" ? qsTr("Hides it, as the tabs are on top.") : qsTr("Shows icons only."); pref: "sidebarCollapsed" }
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
    ACard {
        width: parent.width; title: qsTr("Accessibility")
        ASettingRow { label: qsTr("Text size of the browser"); ASegments { value: Prefs.textScale; options: [{ value: 1, label: "100 %" }, { value: 1.1, label: "110 %" }, { value: 1.2, label: "120 %" }]; onPicked: v => Prefs.set("textScale", v) } }
        SwitchRow { label: qsTr("High contrast"); note: qsTr("Stronger lines and text."); pref: "highContrast" }
    }
    ACard {
        width: parent.width; title: qsTr("Reader view")
        ASettingRow { label: qsTr("Typeface"); ASegments { value: Prefs.readerFont; options: [{ value: "serif", label: qsTr("Serif") }, { value: "sans", label: qsTr("Sans serif") }]; onPicked: v => Prefs.set("readerFont", v) } }
        ASettingRow { label: qsTr("Text size of articles"); ASelect { value: Prefs.readerSize; options: [16, 18, 19, 21, 24, 28].map(s => ({ value: s, label: s + " px" })); onPicked: v => Prefs.set("readerSize", v) } }
    }
}
