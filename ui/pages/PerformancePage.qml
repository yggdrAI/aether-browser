// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

// Everything here is measured by the operating system while the page is open.
APage {
    id: page
    title: qsTr("Performance")
    note: qsTr("Measured from the browser's own processes, only while this page is open.")
    property var rows: []
    property real cache: -1
    property string series: "memory"
    property bool details: false
    readonly property var kinds: ({ browser: qsTr("Interface and graphics"), page: qsTr("Page"), graphics: qsTr("Graphics"), network: qsTr("Network"), audio: qsTr("Audio"), launcher: qsTr("Process launcher"), service: qsTr("Helper") })
    readonly property int asleep: rows.filter(r => r.state === "discarded" || r.state === "unloaded").length
    readonly property int background: rows.filter(r => !r.current && r.state === "active").length
    readonly property var parts: {
        const sum = { page: 0, browser: 0, network: 0, other: 0 };
        for (const p of Resources.processes) sum[p.kind === "graphics" ? "browser" : p.kind in sum ? p.kind : "other"] += p.memory;
        return [{ label: qsTr("Pages"), value: sum.page, color: Theme.series[0] }, { label: qsTr("Interface and graphics"), value: sum.browser, color: Theme.series[1] },
            { label: qsTr("Network"), value: sum.network, color: Theme.series[2] }, { label: qsTr("Helpers"), value: sum.other, color: Theme.series[3] }].filter(p => p.value > 0);
    }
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
            list.push({ id: Number(id), title: t.title || Theme.bareHost(t.url), host: Theme.bareHost(t.url), icon: String(t.view?.icon ?? ""), state: t.state, pid: pid, memory: u.memory ?? 0, cpu: u.cpu ?? 0, awake: t.awakeReason, kept: t.protectedTab, current: t.current });
        }
        for (const r of list) {
            r.shared = (sharing[r.pid] ?? 0) > 1;
            // Heavy: more than 400 MB, or more than 5 % of all cores.
            r.heavy = r.memory > 4e8 ? qsTr("much memory") : r.cpu > 5 ? qsTr("busy") : "";
        }
        rows = list.sort((a, b) => b.memory - a.memory);
    }
    actions: [
        AButton { text: qsTr("Sleep background tabs"); iconName: "moon"; enabled: page.background > 0; onClicked: { page.win.sleepOthers(); again.restart(); } }
    ]
    Timer { id: again; interval: 700; onTriggered: { page.collect(); page.cache = Profiles.cacheSize(); } }

    // ---- one instrument: how much, where it goes, how it changed ------------------
    AGlass {
        width: parent.width; height: dash.height + 56; radius: Theme.radiusLarge + 4
        Column {
            id: dash
            x: 28; y: 28; width: parent.width - 56; spacing: 26
            Flow {
                width: parent.width; spacing: 0
                Figure { height: page.narrow ? 114 : 96; width: dash.width * (page.narrow ? 1 : 0.34); big: true; chosen: page.series === "memory"; label: qsTr("Memory"); value: Theme.bytes(Resources.memory); note: (Resources.exact ? "" : qsTr("partly estimated · ")) + qsTr("%1 % of %2").arg((Resources.memory / Math.max(1, Resources.systemMemory) * 100).toFixed(1)).arg(Theme.bytes(Resources.systemMemory)); onClicked: page.series = "memory" }
                Figure { height: page.narrow ? 114 : 96; width: dash.width * (page.narrow ? 0.333 : 0.22); chosen: page.series === "cpu"; label: qsTr("Processor"); value: Resources.cpu.toFixed(1) + " %"; note: qsTr("of all cores"); onClicked: page.series = "cpu" }
                Figure { height: page.narrow ? 114 : 96; width: dash.width * (page.narrow ? 0.333 : 0.22); chosen: page.series === "gpu"; enabled: Resources.gpu >= 0; label: qsTr("Graphics"); value: Resources.gpu < 0 ? "–" : Resources.gpu.toFixed(1) + " %"; note: Resources.gpu < 0 ? qsTr("the driver tells nothing") : qsTr("%1 of its memory").arg(Theme.bytes(Resources.gpuMemory)); onClicked: page.series = "gpu" }
                Figure { height: page.narrow ? 114 : 96; width: dash.width * (page.narrow ? 0.333 : 0.22); passive: true; label: qsTr("Tabs"); value: page.rows.length; note: page.asleep ? qsTr("%1 asleep").arg(page.asleep) : qsTr("none asleep") }
            }
            TrendLine {
                width: parent.width; implicitHeight: 190; capacity: 150
                values: page.series === "cpu" ? Resources.cpuTrail : page.series === "gpu" ? Resources.gpuTrail : Resources.memoryTrail
                floorMax: page.series === "memory" ? 2e8 : page.series === "gpu" ? 10 : 5
                format: page.series === "memory" ? v => Theme.bytes(v) : v => v.toFixed(1) + " %"
            }
            PartsBar { width: parent.width; parts: page.parts; format: v => Theme.bytes(v) }
        }
    }

    // ---- tabs ---------------------------------------------------------------------
    ACard {
        width: parent.width; title: qsTr("Tabs"); note: page.rows.some(r => r.shared) ? qsTr("* Shares its process with another tab of the same site; the memory is that of the process.") : ""
        spacing: 2
        AText { visible: !page.rows.length; text: qsTr("No web pages open in this window."); color: Theme.textFaint; height: 34 }
        Rows {
            id: tabRows
            rows: page.rows
            Rectangle {
                id: row
                required property int index
                readonly property var modelData: tabRows.at(index)
                readonly property bool sleeping: modelData.state === "discarded" || modelData.state === "unloaded"
                x: -10; width: parent.width + 20; height: 50; radius: Theme.radius; color: over.hovered ? Theme.hover : "transparent"
                HoverHandler { id: over }
                TapHandler { onTapped: page.win.tabs.setCurrent(row.modelData.id) }
                SiteBadge { x: 12; size: 20; icon: row.modelData.icon; host: row.modelData.host; anchors.verticalCenter: parent.verticalCenter; opacity: row.sleeping ? 0.5 : 1 }
                Column {
                    x: 44; width: (page.narrow ? mem.visible ? mem.x : tools.x : mem.x - 134) - x - 10; anchors.verticalCenter: parent.verticalCenter; spacing: 1
                    AText { width: parent.width; text: row.modelData.title; color: row.sleeping ? Theme.textMuted : Theme.text }
                    AText {
                        width: parent.width; font.pixelSize: Theme.tiny; color: row.modelData.heavy ? Theme.warning : Theme.textFaint
                        text: [mem.visible || !row.modelData.memory ? row.modelData.host : Theme.bytes(row.modelData.memory), row.modelData.heavy, ({ active: row.modelData.current ? qsTr("in use") : row.modelData.awake ? qsTr("awake: %1").arg(row.modelData.awake) : qsTr("in the background"), frozen: qsTr("paused"), discarded: qsTr("asleep"), unloaded: qsTr("not loaded yet") })[row.modelData.state] ?? ""].filter(Boolean).join("  ·  ")
                    }
                }
                Rectangle { // share of the heaviest tab
                    visible: !page.narrow && row.modelData.memory > 0
                    anchors { right: mem.left; rightMargin: 14; verticalCenter: parent.verticalCenter } width: 120; height: 4; radius: 2; color: Theme.field
                    Rectangle { height: 4; radius: 2; color: Theme.series[0]; width: parent.width * row.modelData.memory / Math.max(1, page.rows[0]?.memory ?? 1); Behavior on width { NumberAnimation { duration: Theme.slow } } }
                }
                AText { id: mem; visible: row.width > 430; anchors.right: cpu.left; height: parent.height; width: 82; horizontalAlignment: Text.AlignRight; text: row.modelData.memory ? Theme.bytes(row.modelData.memory) + (row.modelData.shared ? " *" : "") : "–" }
                AText { id: cpu; visible: mem.visible; anchors { right: tools.left; rightMargin: 10 } height: parent.height; width: 60; horizontalAlignment: Text.AlignRight; color: Theme.textMuted; text: row.modelData.memory ? row.modelData.cpu.toFixed(1) + " %" : "" }
                Row {
                    id: tools
                    anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    IconButton { iconName: "coffee"; active: row.modelData.kept; tip: row.modelData.kept ? qsTr("Kept awake. Click to allow sleep") : qsTr("Keep awake"); onClicked: { page.win.tabs.set(row.modelData.id, "protectedTab", !row.modelData.kept); page.collect(); } }
                    IconButton { iconName: row.sleeping ? "sun" : "moon"; tip: row.sleeping ? qsTr("Wake") : qsTr("Put to sleep"); enabled: !row.modelData.current; onClicked: { if (row.sleeping) page.win.wakeTab(row.modelData.id); else page.win.sleepTab(row.modelData.id); again.restart(); } }
                    IconButton { iconName: "x"; tip: qsTr("Close"); onClicked: { page.win.closeTab(row.modelData.id); again.restart(); } }
                }
            }
        }
    }

    // ---- saving -------------------------------------------------------------------
    ACard {
        width: parent.width; title: qsTr("Saving")
        SwitchRow { label: qsTr("Put unused tabs to sleep"); note: qsTr("Tabs that play sound, load, or hold unsent text stay awake."); pref: "suspendEnabled" }
        ASettingRow {
            visible: Prefs.suspendEnabled; label: qsTr("Asleep after"); note: qsTr("A sleeping tab gives its memory back and loads again when you return.")
            ASegments { value: Prefs.suspendMinutes; options: [10, 30, 60, 180].map(m => ({ value: m, label: m < 60 ? qsTr("%1 min").arg(m) : qsTr("%1 h").arg(m / 60) })); onPicked: v => Prefs.set("suspendMinutes", v) }
        }
        ASettingRow {
            label: qsTr("Cache on disk"); note: (page.cache < 0 ? "…" : Theme.bytes(page.cache)) + "  ·  " + qsTr("at most %1 MB per profile").arg(Prefs.cacheMb)
            AButton { text: qsTr("Clear cache"); iconName: "trash-2"; onClicked: { Profiles.clearCache(); page.win.toast(qsTr("The cache is being cleared"), "good"); again.restart(); } }
        }
        AButton { text: qsTr("All performance settings"); iconName: "settings"; onClicked: page.win.openPage("settings/performance") }
    }

    // ---- processes ------------------------------------------------------------------
    ACard {
        width: parent.width; spacing: 0
        FoldHead { width: parent.width; text: qsTr("%1 processes").arg(Resources.processes.length); open: page.details; onClicked: page.details = !page.details }
        Rows {
            id: procRows
            rows: page.details ? Resources.processes : []
            Item {
                id: proc
                required property int index
                readonly property var modelData: procRows.at(index)
                width: parent.width; height: 32
                Rectangle { width: parent.width; height: 1; color: Theme.line; opacity: 0.6 }
                AText { height: parent.height; text: page.kinds[proc.modelData.kind] ?? proc.modelData.kind; font.pixelSize: Theme.small }
                AText { x: page.narrow ? 150 : 200; visible: parent.width > 340; height: parent.height; text: proc.modelData.pid; font { pixelSize: Theme.small; family: Theme.mono } color: Theme.textFaint }
                AText { anchors { right: parent.right; rightMargin: 90 } height: parent.height; text: Theme.bytes(proc.modelData.memory); font.pixelSize: Theme.small }
                AText { anchors.right: parent.right; height: parent.height; text: proc.modelData.cpu.toFixed(1) + " %"; font.pixelSize: Theme.small; color: Theme.textMuted }
            }
        }
    }
}
