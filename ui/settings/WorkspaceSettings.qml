// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    readonly property var icons: ["user", "code", "book-open", "clapperboard", "timer", "star", "briefcase", "music", "gamepad-2", "graduation-cap", "heart", "shopping-bag", "folder", "globe"]
    readonly property var profileOptions: Profiles.names.map(n => ({ value: n, label: n })).concat([{ value: "@temporary", label: qsTr("Memory only") }])
    ACard {
        width: parent.width; title: qsTr("Workspaces"); note: qsTr("A workspace groups tabs and bookmarks. That alone does not separate them: sites see the same cookies in every workspace with the same profile. For real separation, give a workspace a profile of its own.")
        Repeater {
            model: Workspaces
            Rectangle {
                id: item
                required property string workspaceId
                required property string name
                required property string iconName
                required property string accent
                required property string profile
                required property string shield
                readonly property bool wide: width > 620
                width: parent.width; height: wide ? 96 : 226; radius: Theme.radius; color: Theme.field; border.color: Theme.line
                Rectangle {
                    x: 12; y: 12; width: 34; height: 34; radius: 10; color: Qt.alpha(item.accent, 0.22); border.color: Qt.alpha(item.accent, 0.6)
                    AIcon { anchors.centerIn: parent; name: item.iconName; color: Theme.text }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: Workspaces.set(item.workspaceId, "icon", section.icons[(section.icons.indexOf(item.iconName) + 1) % section.icons.length]) }
                }
                AField { x: 58; y: 12; width: item.wide ? 200 : remove.x - x - 10; text: item.name; onEditingFinished: { Workspaces.set(item.workspaceId, "name", text); text = item.name; } }
                Row { x: item.wide ? remove.x - 12 - width : 12; y: item.wide ? 18 : 59; spacing: 6
                    Repeater { model: Theme.accents; Rectangle { required property string modelData; width: 22; height: 22; radius: 11; color: modelData; border { width: item.accent === modelData ? 3 : 0; color: Theme.text } HoverHandler { cursorShape: Qt.PointingHandCursor } TapHandler { onTapped: Workspaces.set(item.workspaceId, "accent", modelData) } } } }
                IconButton { id: remove; anchors { right: parent.right; rightMargin: 10 } y: 13; iconName: "trash-2"; tip: qsTr("Delete"); enabled: Workspaces.count > 1; onClicked: { sure.target = item.workspaceId; sure.title = qsTr("Delete “%1”?").arg(item.name); sure.open(); } }
                AText { x: 12; y: item.wide ? 54 : 95; height: 34; text: qsTr("Profile"); color: Theme.textMuted; font.pixelSize: Theme.small }
                ASelect { x: item.wide ? 58 : 66; y: item.wide ? 55 : 96; width: item.wide ? 200 : parent.width - x - 12; height: 32; value: item.profile; options: section.profileOptions; onPicked: v => { Workspaces.set(item.workspaceId, "profile", v); section.win.toast(qsTr("New tabs in “%1” use this profile. Open tabs keep theirs.").arg(item.name), "info"); } }
                AText { x: item.wide ? level.x - 10 - width : 12; y: item.wide ? 54 : 137; height: 34; text: qsTr("Shield"); color: Theme.textMuted; font.pixelSize: Theme.small }
                ASegments { id: level; x: item.wide ? parent.width - 12 - width : 12; y: item.wide ? 55 : 176; width: Math.min(implicitWidth, parent.width - 24); height: 32; value: item.shield; options: [{ value: "default", label: qsTr("As usual") }, { value: "off", label: qsTr("Off") }, { value: "standard", label: qsTr("Standard") }, { value: "strict", label: qsTr("Strict") }]; onPicked: v => Workspaces.set(item.workspaceId, "shield", v) }
            }
        }
        AButton { text: qsTr("New workspace"); iconName: "plus"; onClicked: Workspaces.create(qsTr("New workspace"), "star", Prefs.accent, "default") }
        ADialog { id: sure; property string target; message: qsTr("Its tabs are closed and its bookmarks deleted."); confirmText: qsTr("Delete"); danger: true; onConfirmed: Workspaces.remove(target) }
    }
    ACard {
        width: parent.width; title: qsTr("Profiles"); note: qsTr("Each profile has its own cookies, sign-ins, site data and cache.")
        Repeater {
            model: Profiles.names
            Item { id: prof; required property string modelData; width: parent.width; height: 34
                AIcon { name: "user"; size: 15; anchors.verticalCenter: parent.verticalCenter } AText { x: 28; height: parent.height; text: prof.modelData }
                IconButton { visible: prof.modelData !== "default"; anchors { right: parent.right; verticalCenter: parent.verticalCenter } iconName: "trash-2"; tip: qsTr("Delete"); onClicked: { gone.target = prof.modelData; gone.open(); } } }
        }
        Flow { width: parent.width; spacing: Theme.gap2
            AField { id: name; width: Math.min(200, parent.width - 90); placeholderText: qsTr("Name of a new profile"); onTextEdited: problem.text = "" }
            AButton { text: qsTr("Create"); onClicked: { problem.text = Profiles.create(name.text); if (!problem.text) name.clear(); } }
            AText { id: problem; height: 34; color: Theme.bad; font.pixelSize: Theme.small } }
        ADialog { id: gone; property string target; title: qsTr("Delete the profile “%1”?").arg(target); message: qsTr("You are signed out there at once. The rest of its data is removed at the next start. Workspaces that use it go back to the default profile."); confirmText: qsTr("Delete"); danger: true
            onConfirmed: { for (let i = 0; i < Workspaces.count; ++i) { const w = Workspaces.get(Workspaces.idAt(i)); if (w.profile === target) Workspaces.set(w.id, "profile", "default"); } Profiles.remove(target); } }
    }
}
