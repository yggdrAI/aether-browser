// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    property string recording
    property string problem
    onRecordingChanged: if (win) win.recordingKeys = recording !== ""
    Component.onDestruction: if (win) win.recordingKeys = false
    ACard {
        width: parent.width; title: qsTr("Keyboard shortcuts"); note: qsTr("Click a combination and press the new one. Backspace turns it off, Escape cancels. Combinations used by the desktop never reach AETHER.")
        Repeater {
            model: Shortcuts
            Item {
                id: row
                required property int index
                required property string action
                required property string label
                required property string keys
                required property string defaultKeys
                required property string group
                readonly property bool active: section.recording === action
                readonly property bool first: index === 0 || Shortcuts.data(Shortcuts.index(index - 1, 0), 260) !== group
                width: parent.width; height: (first ? 34 : 0) + 38 + (active && section.problem ? 20 : 0)
                AText { visible: row.first; height: 30; verticalAlignment: Text.AlignBottom; text: row.group; color: Theme.accentText; font.weight: Font.DemiBold; font.pixelSize: Theme.small }
                Item {
                    y: row.first ? 34 : 0; width: parent.width; height: 38
                    AText { width: key.x - 44; height: parent.height; text: row.label }
                    IconButton { visible: row.keys !== row.defaultKeys; anchors { right: key.left; rightMargin: 6; verticalCenter: parent.verticalCenter } iconName: "undo-2"; tip: qsTr("Back to %1").arg(row.defaultKeys); onClicked: { const e = Shortcuts.assign(row.action, row.defaultKeys); if (e) section.win.toast(e, "warning"); } }
                    Rectangle {
                        id: key
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        width: Math.min(170, parent.width * 0.45); height: 30; radius: Theme.radiusSmall; color: Theme.field; border.color: row.active ? Theme.accent : Theme.line
                        activeFocusOnTab: true
                        AText { anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 10); text: row.active ? qsTr("Press keys…") : row.keys || qsTr("off"); font.pixelSize: Theme.small; color: row.active ? Theme.accentText : row.keys ? Theme.text : Theme.textFaint }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: { section.problem = ""; section.recording = row.action; key.forceActiveFocus(); } }
                        onActiveFocusChanged: if (!activeFocus && row.active) section.recording = ""
                        Keys.onPressed: event => {
                            if (!row.active) return;
                            event.accepted = true;
                            const plain = event.modifiers === Qt.NoModifier;
                            if (plain && event.key === Qt.Key_Escape) { section.recording = ""; return; }
                            const text = plain && event.key === Qt.Key_Backspace ? "" : Shortcuts.describe(event.key, event.modifiers);
                            if (!text && !(plain && event.key === Qt.Key_Backspace)) return;
                            section.problem = Shortcuts.assign(row.action, text);
                            if (!section.problem) section.recording = "";
                        }
                    }
                }
                AText { visible: row.active && section.problem !== ""; anchors { right: parent.right; bottom: parent.bottom } text: section.problem; color: Theme.bad; font.pixelSize: Theme.small }
            }
        }
        AButton { text: qsTr("Reset all"); onClicked: Shortcuts.resetAll() }
    }
}
