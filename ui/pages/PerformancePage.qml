// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("Performance")
    note: qsTr("Measured from the browser's own processes, only while this page is open.")
    property var rows: []
    property real cache: -1
    readonly property var kinds: ({ browser: qsTr("Interface"), page: qsTr("Page"), graphics: qsTr("Graphics"), network: qsTr("Network"), audio: qsTr("Audio"), launcher: qsTr("Process launcher"), service: qsTr("Helper") })
    Component.onCompleted: { Resources.watch(2000); cache = Profiles.cacheSize(); }
    Component.onDestruction: Resources.unwatch(2000)
    Connections { target: Resources; function onUpdated() { page.collect(); } }
    onWinChanged: collect()
    function collect() {
        if (!win) return;
        const list = [], sharing = {};
        for (const id in win.views) {
            const t = win.views[id];
            if (!t || t.internal) continue;
            const pid = t.view?.renderProcessPid ?? 0, u = pid && t.state !== "discarded" ? Resources.forPid(pid) : {};
            if (u.memory) sharing[pid] = (sharing[pid] ?? 0) + 1;
            list.push({ id: Number(id), title: t.title || Theme.bareHost(t.url), host: Theme.bareHost(t.url), state: t.state, pid: pid, memory: u.memory ?? 0, cpu: u.cpu ?? 0, awake: t.awakeReason, kept: t.protectedTab, current: t.current });
        }
        for (const r of list) r.shared = (sharing[r.pid] ?? 0) > 1;
        rows = list.sort((a, b) => b.memory - a.memory);
    }
    actions: [ AButton { text: qsTr("Sleep background tabs"); iconName: "moon"; onClicked: { page.win.sleepOthers(); again.restart(); } } ]
    Timer { id: again; interval: 700; onTriggered: page.collect() }

    Flow {
        width: parent.width; spacing: Theme.gap3
        readonly property int columns: width < 760 ? 2 : 4
        readonly property real cell: Math.floor((width - (columns - 1) * spacing) / columns)
        StatTile { width: parent.cell; iconName: "memory-stick"; label: qsTr("Memory, all processes"); value: Theme.bytes(Resources.memory); note: (Resources.exact ? "" : qsTr("partly estimated · ")) + qsTr("%1 % of %2").arg((Resources.memory / Resources.systemMemory * 100).toFixed(0)).arg(Theme.bytes(Resources.systemMemory)) }
        StatTile { width: parent.cell; iconName: "cpu"; label: qsTr("Processor"); value: Resources.cpu.toFixed(1) + " %"; note: qsTr("of all cores together") }
        StatTile { width: parent.cell; iconName: "layers"; label: qsTr("Tabs in this window"); value: page.rows.length; note: qsTr("%1 asleep or not loaded").arg(page.rows.filter(r => r.state === "discarded" || r.state === "unloaded").length) }
        StatTile { width: parent.cell; iconName: "hard-drive"; label: qsTr("Cache on disk"); value: page.cache < 0 ? "…" : Theme.bytes(page.cache); note: qsTr("at most %1 MB per profile").arg(Prefs.cacheMb) }
    }
    Row {
        width: parent.width; spacing: Theme.gap4
        ACard { width: (parent.width - parent.spacing) / 2; title: qsTr("Memory"); spacing: 14; TrendLine { width: parent.width; values: Resources.memoryTrail; floorMax: 2e8; format: v => Theme.bytes(v) } }
        ACard { width: (parent.width - parent.spacing) / 2; title: qsTr("Processor"); spacing: 14; TrendLine { width: parent.width; values: Resources.cpuTrail; floorMax: 5; format: v => v.toFixed(1) + " %" } }
    }
    ACard {
        width: parent.width; title: qsTr("Tabs"); note: qsTr("Pages of the same site may share a process; its memory is then shown for each of them.")
        AText { visible: !page.rows.length; text: qsTr("No web pages open in this window."); color: Theme.textFaint }
        Repeater {
            model: page.rows
            Item {
                id: row
                required property var modelData
                width: parent.width; height: 38
                SiteBadge { host: row.modelData.host; anchors.verticalCenter: parent.verticalCenter }
                AText { x: 30; width: parent.width - 480; height: parent.height; text: row.modelData.title }
                AText {
                    anchors { right: mem.left; rightMargin: 14 } height: parent.height; width: 190; horizontalAlignment: Text.AlignRight; font.pixelSize: Theme.small; color: Theme.textFaint
                    text: ({ active: row.modelData.current ? qsTr("in use") : row.modelData.awake ? qsTr("awake: %1").arg(row.modelData.awake) : qsTr("in the background"), frozen: qsTr("paused"), discarded: qsTr("asleep"), unloaded: qsTr("not loaded yet") })[row.modelData.state] ?? ""
                }
                AText { id: mem; anchors { right: cpu.left } height: parent.height; width: 90; horizontalAlignment: Text.AlignRight; text: row.modelData.memory ? Theme.bytes(row.modelData.memory) + (row.modelData.shared ? " *" : "") : "–" }
                AText { id: cpu; anchors { right: tools.left; rightMargin: 10 } height: parent.height; width: 60; horizontalAlignment: Text.AlignRight; color: Theme.textMuted; text: row.modelData.memory ? row.modelData.cpu.toFixed(1) + " %" : "" }
                Row { id: tools; anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    IconButton { iconName: "coffee"; active: row.modelData.kept; tip: row.modelData.kept ? qsTr("Kept awake. Click to allow sleep") : qsTr("Keep awake"); onClicked: { page.win.tabs.set(row.modelData.id, "protectedTab", !row.modelData.kept); page.collect(); } }
                    IconButton { iconName: "moon"; tip: qsTr("Put to sleep"); enabled: row.modelData.state === "active" || row.modelData.state === "frozen"; onClicked: { page.win.sleepTab(row.modelData.id); again.restart(); } }
                    IconButton { iconName: "x"; tip: qsTr("Close"); onClicked: { page.win.closeTab(row.modelData.id); again.restart(); } } }
            }
        }
    }
    ACard {
        width: parent.width; title: qsTr("Processes")
        Repeater {
            model: Resources.processes
            Item {
                id: proc
                required property var modelData
                width: parent.width; height: 26
                AText { height: parent.height; text: page.kinds[proc.modelData.kind] ?? proc.modelData.kind; font.pixelSize: Theme.small }
                AText { x: 180; height: parent.height; text: proc.modelData.pid; font.pixelSize: Theme.small; color: Theme.textFaint }
                AText { anchors { right: parent.right; rightMargin: 90 } height: parent.height; text: Theme.bytes(proc.modelData.memory); font.pixelSize: Theme.small }
                AText { anchors.right: parent.right; height: parent.height; text: proc.modelData.cpu.toFixed(1) + " %"; font.pixelSize: Theme.small; color: Theme.textMuted }
            }
        }
    }
    AButton { text: qsTr("Performance settings"); iconName: "settings"; onClicked: page.win.openPage("settings/performance") }
}
