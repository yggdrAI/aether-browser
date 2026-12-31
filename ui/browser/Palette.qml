// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// One field for everything: commands, open tabs, settings, bookmarks, history.
APopup {
    id: palette
    required property var win
    property var hits: []
    property int at: 0
    parent: Overlay.overlay
    x: Math.round((parent.width - width) / 2); y: Math.round(parent.height * 0.14)
    width: Math.min(660, parent.width - 40); padding: 10
    modal: true; focus: true
    transformOrigin: Popup.Top
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.scrim, 0.35); Behavior on opacity { NumberAnimation { duration: Theme.normal } } }

    property bool onlyTabs: false
    function show(text, tabsOnly) { onlyTabs = tabsOnly ?? false; field.text = text ?? ""; look(); open(); field.forceActiveFocus(); }
    function matches(text, words) { const t = text.toLowerCase(); return words.every(w => t.includes(w)); }
    // Earlier and whole-word matches first.
    function rank(text, words) { const t = text.toLowerCase(); return words.reduce((s, w) => { const i = t.indexOf(w); return s + (i === 0 ? 0 : t[i - 1] === " " ? 2 : 5); }, 0); }
    function look() {
        const words = field.text.trim().toLowerCase().split(/\s+/).filter(Boolean), found = [];
        const add = (kind, icon, title, note, run) => found.push({ kind, icon, title, note, run, order: rank(title, words) });
        if (!onlyTabs) for (const c of Shortcuts.list()) if (c.action !== "palette" && matches(c.label, words)) add(0, win.icons[c.action] ?? "command", c.label, c.keys, () => win.commands[c.action]());
        const tabs = win.tabs;
        for (let i = 0; i < Workspaces.count; ++i) {
            const space = Workspaces.get(Workspaces.idAt(i));
            for (const id of tabs.idsIn(space.id)) {
                const title = tabs.get(id, "title") || String(tabs.get(id, "url"));
                if (id !== tabs.current && matches(title + " " + tabs.get(id, "url"), words)) add(1, "layers", title, qsTr("Open tab in %1").arg(space.name), () => tabs.setCurrent(id));
            }
        }
        if (words.length && !onlyTabs) {
            for (const s of SettingsIndex.entries) if (matches(s.label, words)) add(2, "settings", s.label, qsTr("Setting"), () => win.showSetting(s.file, s.label));
            for (const s of Library.suggest(field.text, tabs.workspace, 6)) add(3, s.kind === "bookmark" ? "bookmark" : "clock", s.title || s.url, Theme.bareHost(s.url), () => win.openTab(s.url));
        }
        found.sort((a, b) => words.length ? a.order - b.order || a.kind - b.kind : b.kind - a.kind);
        hits = found.slice(0, 40);
        at = 0;
        list.positionViewAtBeginning();
    }
    function run(hit) { if (!hit) return; close(); Qt.callLater(hit.run); }

    contentItem: Column {
        spacing: 6
        AField {
            id: field
            width: parent.width; height: 46; iconName: "search"
            placeholderText: palette.onlyTabs ? qsTr("Search the open tabs") : qsTr("Commands, tabs, settings, history")
            onTextEdited: palette.look()
            Keys.onDownPressed: palette.at = Math.min(palette.hits.length - 1, palette.at + 1)
            Keys.onUpPressed: palette.at = Math.max(0, palette.at - 1)
            onAccepted: palette.run(palette.hits[palette.at])
        }
        ListView {
            id: list
            width: parent.width; height: Math.min(contentHeight, 9 * 42)
            clip: true
            model: palette.hits
            currentIndex: palette.at
            highlightMoveDuration: 0
            Rectangle { // the chosen one; it glides along
                parent: list.contentItem; z: -1; visible: palette.hits.length > 0
                y: palette.at * 42; width: list.width; height: 42; radius: Theme.radius; color: Theme.accentSoft
                Behavior on y { NumberAnimation { duration: Theme.fast; easing.type: Easing.OutCubic } }
            }
            delegate: Rectangle {
                id: hit
                required property var modelData
                required property int index
                width: list.width; height: 42; radius: Theme.radius
                color: "transparent"
                AIcon { x: 11; anchors.verticalCenter: parent.verticalCenter; size: 15; name: hit.modelData.icon; color: palette.at === hit.index ? Theme.accentText : Theme.textMuted }
                AText { x: 38; width: parent.width - x - note.width - 24; height: parent.height; text: hit.modelData.title }
                AText { id: note; anchors { right: parent.right; rightMargin: 12 } width: Math.min(implicitWidth, 200); height: parent.height; text: hit.modelData.note; font.pixelSize: Theme.small; color: Theme.textFaint }
                HoverHandler { onPointChanged: palette.at = hit.index }
                TapHandler { onTapped: palette.run(hit.modelData) }
                Accessible.role: Accessible.ListItem
                Accessible.name: hit.modelData.title
            }
        }
        AText { visible: !palette.hits.length; x: 12; height: 36; text: qsTr("Nothing found"); color: Theme.textFaint }
    }
}
