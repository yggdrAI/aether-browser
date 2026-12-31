// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    Component.onCompleted: Desktop.refresh()
    ACard {
        id: match
        readonly property bool on: Prefs.theme === "auto" && Prefs.colours === "wallpaper" && Prefs.backdrop === "wallpaper"
        width: parent.width; title: qsTr("My desktop"); note: Desktop.wallpaper ? qsTr("Takes light or dark, the colours and a blurred copy of your wallpaper, and changes with them.") : qsTr("No wallpaper was found. AETHER knows the notes of common wallpaper programs, KDE and GNOME.")
        Item {
            width: parent.width; height: 96
            Rectangle {
                id: thumb
                width: Math.min(170, parent.width * 0.4); height: 96; radius: Theme.radius; color: Theme.field; clip: true
                Image { anchors.fill: parent; anchors.margins: 1; source: Desktop.wallpaper ? "image://blurred/0/" + encodeURIComponent(Desktop.wallpaper) + "?" + Desktop.revision : ""; sourceSize.width: 340; fillMode: Image.PreserveAspectCrop; asynchronous: true }
                AIcon { visible: !Desktop.wallpaper; anchors.centerIn: parent; name: "monitor"; size: 24 }
            }
            Column {
                anchors { left: thumb.right; leftMargin: 18; right: parent.right; verticalCenter: parent.verticalCenter } spacing: 12
                Row { spacing: 8; visible: Desktop.wallpaper !== ""
                    Repeater { model: [Desktop.accent, Desktop.darkTone, Desktop.lightTone]; Rectangle { required property color modelData; width: 26; height: 26; radius: 13; color: modelData; border.color: Theme.lineStrong } } }
                AButton { kind: match.on ? "plain" : "primary"; iconName: match.on ? "check" : "sparkles"; text: match.on ? qsTr("Matches your desktop") : qsTr("Match my desktop"); enabled: Desktop.wallpaper !== ""
                    onClicked: { const on = match.on; Prefs.set("theme", on ? "dark" : "auto"); Prefs.set("colours", on ? "own" : "wallpaper"); Prefs.set("backdrop", on ? "glow" : "wallpaper"); if (!on) Prefs.set("scene", "glass"); else Prefs.reset("scene"); } }
            }
        }
        ASettingRow { label: qsTr("Colours from"); ASegments { value: Prefs.colours; options: [{ value: "own", label: qsTr("The look") }, { value: "wallpaper", label: qsTr("Wallpaper") }, { value: "desktop", label: qsTr("Desktop accent") }]; onPicked: v => Prefs.set("colours", v) } }
        AText { visible: Prefs.colours === "desktop" && !Desktop.systemAccent.valid; width: parent.width; wrapMode: Text.Wrap; font.pixelSize: Theme.small; color: Theme.warning; text: qsTr("Your desktop does not say which accent it uses, so the look stays.") }
    }
    ACard {
        width: parent.width; title: qsTr("Looks"); note: qsTr("A look sets colours and the new tab page. Everything can be changed below.")
        Flow {
            width: parent.width; spacing: 12
            Repeater {
                model: Theme.looks
                AbstractButton {
                    id: look
                    required property var modelData
                    readonly property bool on: Theme.isLook(modelData)
                    readonly property color tone: modelData.theme === "light" ? modelData.lightColor : modelData.surfaceColor
                    width: Math.floor((parent.width + 12) / (parent.width < 420 ? 2 : parent.width < 660 ? 3 : 4)) - 12; height: 118; hoverEnabled: true
                    Accessible.role: Accessible.RadioButton; Accessible.name: modelData.name; Accessible.checked: on
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    onClicked: Theme.putOn(modelData)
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
    }
    ACard {
        width: parent.width; title: qsTr("Theme")
        ASettingRow { label: qsTr("Colours"); ASegments { value: Prefs.theme; options: [{ value: "dark", label: qsTr("Dark"), icon: "moon" }, { value: "light", label: qsTr("Light"), icon: "sun" }, { value: "auto", label: qsTr("Desktop"), icon: "monitor" }]; onPicked: v => Prefs.set("theme", v) } }
        ASettingRow {
            id: accentRow
            natural: 364; visible: !Theme.follows; label: qsTr("Accent"); note: Prefs.workspaceAccents ? qsTr("Used where a workspace has no accent of its own, and for new workspaces.") : ""
            Flow { spacing: 8; width: Math.min(364, accentRow.width)
                Repeater { model: Theme.accents
                    Rectangle { required property string modelData; width: 26; height: 26; radius: 13; color: modelData; border { width: Prefs.accent === modelData ? 3 : 0; color: Theme.text }
                        TapHandler { onTapped: Prefs.set("accent", modelData) } HoverHandler { cursorShape: Qt.PointingHandCursor } } }
                AField { width: 92; height: 28; text: Prefs.accent; failed: !acceptableInput; validator: RegularExpressionValidator { regularExpression: /#[0-9a-fA-F]{6}/ } onEditingFinished: Prefs.set("accent", text) }
            }
        }
        ASettingRow {
            id: toneRow
            natural: 364; visible: Theme.dark && !Theme.toned; label: qsTr("Background"); note: qsTr("All dark surfaces follow this tone.")
            Flow { spacing: 8; width: Math.min(364, toneRow.width)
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
        width: parent.width; title: qsTr("Glass"); note: qsTr("Menus, panels and the cards of the new tab page. High contrast switches it off.")
        SwitchRow { label: qsTr("Frosted glass"); note: qsTr("Blurs what is behind. Off makes these surfaces solid."); pref: "frost" }
        SwitchRow { label: qsTr("Glass everywhere"); note: qsTr("Settings, history and the other pages of AETHER let the background through as well."); pref: "glassPages" }
        ASettingRow { label: qsTr("Behind the glass"); ASegments { value: Prefs.backdrop; options: [{ value: "glow", label: qsTr("Glow") }, { value: "wallpaper", label: qsTr("Wallpaper") }, { value: "picture", label: qsTr("Picture") }]; onPicked: v => { if (v === "picture" && !Prefs.backdropPicture) choose.open(); else Prefs.set("backdrop", v); } } }
        ASettingRow { visible: Prefs.backdrop === "picture"; label: qsTr("Picture"); AButton { text: qsTr("Choose"); iconName: "image"; onClicked: choose.open() } }
        ASettingRow { visible: Theme.backdropFile !== ""; label: qsTr("Blur of the background"); ASlider { from: 0; to: 100; stepSize: 5; value: Prefs.backdropBlur; Accessible.name: qsTr("Blur of the background"); onPressedChanged: if (!pressed) Prefs.set("backdropBlur", Math.round(value)) } }
        ASettingRow { visible: Theme.backdropFile !== ""; label: qsTr("Dim the background"); ASlider { from: 0.1; to: 0.9; value: Prefs.backdropDim; Accessible.name: qsTr("Dim the background"); onMoved: Prefs.set("backdropDim", value) } }
        FileDialog { id: choose; nameFilters: [qsTr("Pictures (*.jpg *.jpeg *.png *.webp *.avif)")]; onAccepted: { Prefs.set("backdropPicture", App.localPath(selectedFile)); Prefs.set("backdrop", "picture"); } }
        ASettingRow { visible: Prefs.frost; label: qsTr("Blur of the glass"); ASlider { from: 0; to: 1; value: Prefs.glassBlur; Accessible.name: qsTr("Blur"); onMoved: Prefs.set("glassBlur", value) } }
        ASettingRow { visible: Prefs.frost; label: qsTr("Tint"); note: qsTr("More is easier to read, less shows more of what is behind."); ASlider { from: 0.25; to: 0.92; value: Prefs.glassTint; Accessible.name: qsTr("Tint"); onMoved: Prefs.set("glassTint", value) } }
        ASettingRow { visible: Prefs.frost; label: qsTr("Light on the edge"); ASlider { from: 0; to: 1; value: Prefs.glassShine; Accessible.name: qsTr("Light on the edge"); onMoved: Prefs.set("glassShine", value) } }
    }
    ACard {
        width: parent.width; title: qsTr("Effects")
        SwitchRow { label: qsTr("Translucent window"); note: qsTr("Lets the desktop shine through the sidebar and toolbar. Blur comes from the compositor."); pref: "translucent" }
        ASettingRow { visible: Prefs.translucent; label: qsTr("Strength of the glass"); note: qsTr("%1 % of the desktop shows through").arg(Math.round(100 - Prefs.glassOpacity * 100)); ASlider { from: 0; to: 0.5; value: 1 - Prefs.glassOpacity; Accessible.name: qsTr("Strength of the glass"); onMoved: Prefs.set("glassOpacity", 1 - value) } }
        SwitchRow { label: qsTr("Animations"); note: App.reducedMotion ? qsTr("Your desktop asks for less motion, so they stay off.") : ""; pref: "animations" }
        ASettingRow { visible: Theme.moving; label: qsTr("Style of animations"); note: Prefs.motionStyle === "lively" ? qsTr("With a small spring at the end.") : Prefs.motionStyle === "fade" ? qsTr("Menus, pages and messages only fade. Panels and tabs still slide.") : qsTr("Quick at first, then a gentle stop."); ASegments { value: Prefs.motionStyle; options: [{ value: "smooth", label: qsTr("Smooth") }, { value: "lively", label: qsTr("Lively") }, { value: "fade", label: qsTr("Calm") }]; onPicked: v => Prefs.set("motionStyle", v) } }
        ASettingRow { visible: Theme.moving; label: qsTr("Speed of animations"); ASegments { value: Prefs.motion; options: [{ value: 0.6, label: qsTr("Quick") }, { value: 1, label: qsTr("Normal") }, { value: 1.6, label: qsTr("Calm") }]; onPicked: v => Prefs.set("motion", v) } }
        ASettingRow { label: qsTr("Window buttons"); note: qsTr("Automatic shows them where the desktop does not arrange windows itself."); ASegments { value: Prefs.windowControls; options: [{ value: "auto", label: qsTr("Automatic") }, { value: "show", label: qsTr("Show") }, { value: "hide", label: qsTr("Hide") }]; onPicked: v => Prefs.set("windowControls", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("Text and accessibility")
        ASettingRow {
            label: qsTr("Typeface of the browser")
            ASelect {
                readonly property var there: Qt.fontFamilies()
                value: Prefs.font; onPicked: v => Prefs.set("font", v)
                options: [{ value: "", label: "Inter" }].concat(["Adwaita Sans", "Cantarell", "DejaVu Sans", "Fira Sans", "IBM Plex Sans", "Lato", "Liberation Sans", "Noto Sans", "Open Sans", "Roboto", "Source Sans 3", "Ubuntu", "JetBrains Mono"].filter(f => there.includes(f)).map(f => ({ value: f, label: f })))
            }
        }
        ASettingRow { label: qsTr("Text size of the browser"); ASegments { value: Prefs.textScale; options: [{ value: 1, label: "100 %" }, { value: 1.1, label: "110 %" }, { value: 1.2, label: "120 %" }]; onPicked: v => Prefs.set("textScale", v) } }
        SwitchRow { label: qsTr("High contrast"); note: qsTr("Stronger lines and text."); pref: "highContrast" }
    }
    ACard {
        width: parent.width; title: qsTr("Reader view")
        ASettingRow { label: qsTr("Typeface"); ASegments { value: Prefs.readerFont; options: [{ value: "serif", label: qsTr("Serif") }, { value: "sans", label: qsTr("Sans serif") }]; onPicked: v => Prefs.set("readerFont", v) } }
        ASettingRow { label: qsTr("Text size of articles"); ASelect { value: Prefs.readerSize; options: [16, 18, 19, 21, 24, 28].map(s => ({ value: s, label: s + " px" })); onPicked: v => Prefs.set("readerSize", v) } }
    }
}
