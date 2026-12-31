// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// Sound and picture of the page in front, whatever its own player can do.
Flickable {
    id: panel
    required property var win
    readonly property var tab: win.currentTab
    property var now: null
    contentHeight: list.height; clip: true; boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { width: 6 }
    function act(what, value) { const t = tab; if (t) t.media(what, value, s => { if (panel && t === panel.tab) panel.now = s; }); }
    onTabChanged: { now = null; act(""); }
    Timer { interval: 500; repeat: true; running: panel.visible && panel.win.active; triggeredOnStart: true; onTriggered: panel.act("") }
    function clock(s) { s = Math.max(0, Math.floor(s)); const h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60; return (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(s % 60).padStart(2, "0"); }
    // Tabs with sound, other than this one.
    readonly property var others: {
        const out = [];
        panel.now;
        for (const id in win.views) { const t = win.views[id]; if (t && t !== tab && t.audible) out.push({ id: Number(id), title: t.title, muted: t.muted, host: Theme.bareHost(t.url), icon: String(t.view?.icon ?? "") }); }
        return out;
    }
    component Dial: Item {
        id: dial
        property string label
        property string shown
        property alias from: knob.from
        property alias to: knob.to
        property real value
        signal moved(real v)
        width: parent.width; height: 46
        AText { height: 20; text: dial.label; color: Theme.textMuted; font.pixelSize: Theme.small }
        AText { anchors.right: parent.right; height: 20; text: dial.shown; font.pixelSize: Theme.small }
        ASlider { id: knob; y: 20; width: parent.width; Accessible.name: dial.label; onMoved: dial.moved(value); Binding on value { when: !knob.pressed; value: dial.value } }
    }
    Column {
        id: list
        width: panel.width - 8; spacing: 14
        EmptyState { visible: !panel.now; width: parent.width; iconName: "music"; text: qsTr("Nothing to play here"); note: qsTr("Open a page with a video or sound. Players inside a frame of another site cannot be reached.") }
        Column {
            visible: !!panel.now; width: parent.width; spacing: 14
            Column { width: parent.width; spacing: 3
                AText { width: parent.width; text: panel.now?.title ?? ""; font.weight: Font.DemiBold; font.pixelSize: Theme.title; wrapMode: Text.Wrap; maximumLineCount: 2 }
                AText { width: parent.width; font.pixelSize: Theme.small; color: Theme.textFaint; text: [panel.now?.artist, panel.now?.video ? panel.now.width + " × " + panel.now.height : "", panel.now?.dropped ? qsTr("%1 of %2 pictures dropped").arg(panel.now.dropped).arg(panel.now.frames) : ""].filter(Boolean).join("  ·  ") } }
            Dial { visible: (panel.now?.length ?? 0) > 0; label: panel.clock(panel.now?.time ?? 0); shown: panel.clock(panel.now?.length ?? 0); to: Math.max(1, panel.now?.length ?? 1); value: panel.now?.time ?? 0; onMoved: v => panel.act("seek", v) }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter; spacing: 8
                IconButton { width: 38; height: 38; iconName: "skip-back"; tip: qsTr("10 seconds back"); onClicked: panel.act("skip", -10) }
                IconButton { width: 46; height: 38; iconSize: 21; active: true; iconName: panel.now?.paused ? "play" : "pause"; tip: panel.now?.paused ? qsTr("Play") : qsTr("Pause"); onClicked: panel.act("toggle") }
                IconButton { width: 38; height: 38; iconName: "skip-forward"; tip: qsTr("10 seconds ahead"); onClicked: panel.act("skip", 10) }
                IconButton { width: 38; height: 38; iconName: panel.now?.muted ? "volume-x" : "volume-2"; tip: qsTr("Mute"); onClicked: panel.act("mute") }
                IconButton { width: 38; height: 38; iconName: "repeat"; active: panel.now?.loop ?? false; tip: qsTr("Repeat"); onClicked: panel.act("loop") }
            }
            AButton { visible: panel.now?.video ?? false; width: parent.width; kind: panel.now?.filled ? "primary" : "plain"; iconName: "maximize"; text: panel.now?.filled ? qsTr("Back to the page") : qsTr("Fill the tab with the video"); onClicked: panel.act("fill", !panel.now.filled) }
            Dial { label: qsTr("Speed"); shown: (panel.now?.rate ?? 1).toFixed(2) + " ×"; from: 0.25; to: 4; value: panel.now?.rate ?? 1; onMoved: v => panel.act("rate", Math.round(v * 20) / 20) }
            // One slider: up to 100 % the player's own volume, above it an amplifier.
            Dial { label: qsTr("Volume"); readonly property real sum: (panel.now?.boost ?? 1) > 1 ? panel.now.boost : panel.now?.volume ?? 1; shown: Math.round(sum * 100) + " %"; from: 0; to: panel.now?.canBoost ? 4 : 1; value: sum
                onMoved: v => { panel.act("volume", Math.min(1, v)); if (panel.now?.canBoost && (v > 1 || panel.now.boost > 1)) panel.act("boost", Math.max(1, v)); } }
            ASettingRow { visible: panel.now?.canBoost ?? false; label: qsTr("Even loudness"); note: qsTr("Quiet speech louder, loud scenes softer."); ASwitch { Accessible.name: qsTr("Even loudness"); on: panel.now?.night ?? false; onFlipped: v => panel.act("night", v) } }
            AText { visible: !(panel.now?.canBoost ?? true); width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 3; font.pixelSize: Theme.small; color: Theme.textFaint; text: qsTr("This sound comes from another site or is protected, so it cannot be amplified.") }
            Row { spacing: 8
                AButton { height: 32; text: (panel.now?.from ?? -1) >= 0 ? qsTr("From %1").arg(panel.clock(panel.now.from)) : qsTr("Repeat from here"); onClicked: panel.act("from") }
                AButton { height: 32; enabled: (panel.now?.from ?? -1) >= 0; text: (panel.now?.to ?? -1) >= 0 ? qsTr("To %1").arg(panel.clock(panel.now.to)) : qsTr("to here"); onClicked: panel.act("to") }
                IconButton { visible: (panel.now?.from ?? -1) >= 0; iconName: "x"; tip: qsTr("End the repetition"); onClicked: panel.act("endless") }
            }
            Column {
                visible: panel.now?.video ?? false; width: parent.width; spacing: 8
                Rectangle { width: parent.width; height: 1; color: Theme.line }
                Item { width: parent.width; height: 28
                    AText { height: parent.height; text: qsTr("Picture"); font.weight: Font.DemiBold }
                    AButton { anchors.right: parent.right; height: 28; text: qsTr("Reset"); onClicked: panel.act("plain") } }
                Repeater {
                    model: [["brightness", qsTr("Brightness"), 0.4, 2], ["contrast", qsTr("Contrast"), 0.5, 2], ["saturate", qsTr("Colour"), 0, 2.5], ["zoom", qsTr("Zoom"), 1, 3]]
                    Dial { required property var modelData; label: modelData[1]; from: modelData[2]; to: modelData[3]; value: panel.now?.[modelData[0]] ?? 1; shown: Math.round(value * 100) + " %"; onMoved: v => panel.act("look", { [modelData[0]]: Math.round(v * 100) / 100 }) }
                }
                ASettingRow { label: qsTr("Mirror"); ASwitch { Accessible.name: qsTr("Mirror"); on: panel.now?.mirror ?? false; onFlipped: v => panel.act("look", { mirror: v }) } }
            }
        }
        AText { visible: panel.others.length > 0; text: qsTr("Other tabs with sound"); font.weight: Font.DemiBold }
        Repeater {
            model: panel.others
            Item {
                id: row
                required property var modelData
                width: list.width; height: 34
                SiteBadge { size: 18; icon: row.modelData.icon; host: row.modelData.host; anchors.verticalCenter: parent.verticalCenter }
                AText { x: 28; width: parent.width - 100; height: parent.height; text: row.modelData.title; TapHandler { onTapped: panel.win.tabs.setCurrent(row.modelData.id) } }
                IconButton { anchors { right: parent.right; rightMargin: 34 } iconName: "pause"; tip: qsTr("Pause"); onClicked: panel.win.views[row.modelData.id]?.media("pause") }
                IconButton { anchors.right: parent.right; iconName: row.modelData.muted ? "volume-x" : "volume-2"; tip: qsTr("Mute"); onClicked: panel.win.tabs.set(row.modelData.id, "muted", !row.modelData.muted) }
            }
        }
    }
}
