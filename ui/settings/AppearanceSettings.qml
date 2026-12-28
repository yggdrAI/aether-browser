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
    ACard {
        width: parent.width; title: qsTr("Looks"); note: qsTr("A look sets colours and the new tab page. Everything can be changed below.")
        Flow {
            width: parent.width; spacing: 12
            Repeater {
                model: Theme.looks
                AbstractButton {
                    id: look
                    required property var modelData
                    readonly property bool on: ["theme", "accent", "scene"].every(k => Prefs[k] === modelData[k]) && (modelData.theme === "light" || Prefs.surfaceColor === modelData.surfaceColor)
                    readonly property color tone: modelData.theme === "light" ? "#f2f1f7" : modelData.surfaceColor
                    width: (parent.width - 24) / 3; height: 118; hoverEnabled: true
                    Accessible.role: Accessible.RadioButton; Accessible.name: modelData.name; Accessible.checked: on
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    onClicked: { for (const k in modelData) if (k !== "name") Prefs.set(k, modelData[k]); }
                    background: null
                    contentItem: Item {
                        Rectangle {
                            id: face
                            width: parent.width; height: 88; radius: Theme.radius + 2; color: look.tone; clip: true
                            Glow { visible: look.modelData.scene !== "plain"; x: (parent.width - width) / 2; y: 46; width: parent.width * 1.1; height: 90; color: Qt.alpha(look.modelData.accent, 0.6) }
                            Rectangle { x: 8; y: 8; width: parent.width * 0.24; height: 72; radius: 6; color: look.modelData.theme === "light" ? "#ffffff" : "#16ffffff"
                                Column { x: 7; y: 9; spacing: 6; Repeater { model: 4; Rectangle { required property int index; width: face.width * 0.24 - 14; height: 6; radius: 3; color: index === 1 ? look.modelData.accent : look.modelData.theme === "light" ? "#20000000" : "#26ffffff" } } } }
                            Rectangle { x: parent.width * 0.24 + 18; y: 10; width: parent.width * 0.5; height: 9; radius: 5; color: look.modelData.theme === "light" ? "#20000000" : "#26ffffff" }
                            Rectangle { anchors.fill: parent; radius: parent.radius; color: "transparent"; border { width: look.on ? 2 : 1; color: look.on ? Theme.accent : look.hovered ? Theme.lineStrong : Theme.line } }
                        }
                        AText { y: 94; x: 4; text: look.modelData.name; font.pixelSize: Theme.small; color: look.on ? Theme.text : Theme.textMuted; font.weight: look.on ? Font.DemiBold : Font.Normal }
                        AIcon { visible: look.on; anchors.right: parent.right; y: 95; name: "check"; size: 14; color: Theme.accentText }
                    }
                    AFocusRing { target: look }
                }
            }
        }
        ASettingRow { label: qsTr("New tab page"); ASegments { value: Prefs.scene; options: [{ value: "horizon", label: qsTr("Horizon") }, { value: "dawn", label: qsTr("Dawn") }, { value: "plain", label: qsTr("Plain") }]; onPicked: v => Prefs.set("scene", v) } }
    }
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
        SwitchRow { label: qsTr("Animations"); note: App.reducedMotion ? qsTr("Your desktop asks for less motion, so they stay off.") : ""; pref: "animations" }
        ASettingRow { label: qsTr("Window buttons"); note: qsTr("Automatic shows them where the desktop does not arrange windows itself."); ASegments { value: Prefs.windowControls; options: [{ value: "auto", label: qsTr("Automatic") }, { value: "show", label: qsTr("Show") }, { value: "hide", label: qsTr("Hide") }]; onPicked: v => Prefs.set("windowControls", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("Tabs")
        ASettingRow { label: qsTr("Place of the tabs"); note: Prefs.tabLayout === "top" ? qsTr("The sidebar shrinks to a slim rail.") : ""; ASegments { value: Prefs.tabLayout; options: [{ value: "side", label: qsTr("Sidebar"), icon: "panel-left" }, { value: "top", label: qsTr("On top"), icon: "panel-top" }]; onPicked: v => Prefs.set("tabLayout", v) } }
        SwitchRow { label: qsTr("Slim sidebar"); note: Prefs.tabLayout === "top" ? qsTr("Hides it, as the tabs are on top.") : qsTr("Shows icons only."); pref: "sidebarCollapsed" }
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
