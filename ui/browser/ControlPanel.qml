// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// What the browser takes from the computer, and how much it may take.
Flickable {
    id: panel
    required property var win
    property var rows: []
    contentHeight: list.height; clip: true; boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar { width: 6 }
    Component.onCompleted: { Resources.watch(2000); collect(); }
    Component.onDestruction: Resources.unwatch(2000)
    Connections { target: Resources; function onUpdated() { panel.collect(); } }
    function collect() {
        const out = [];
        for (const id in win.views) {
            const t = win.views[id], pid = t?.view?.renderProcessPid ?? 0;
            if (!t || t.internal || !pid || t.state === "discarded") continue;
            const u = Resources.forPid(pid);
            out.push({ id: Number(id), title: t.title || Theme.bareHost(t.url), host: Theme.bareHost(t.url), icon: String(t.view.icon ?? ""), memory: u.memory ?? 0, cpu: u.cpu ?? 0, shown: t.shown, frozen: t.state === "frozen" });
        }
        rows = out.sort((a, b) => b.memory + b.cpu * 2e7 - a.memory - a.cpu * 2e7).slice(0, 8);
    }
    component Meter: Column {
        id: meter
        property string label
        property string value
        property real share
        property bool over: false
        width: parent.width; spacing: 7
        Item { width: parent.width; height: 24
            AText { height: parent.height; text: meter.label; color: Theme.textMuted }
            AText { anchors.right: parent.right; height: parent.height; text: meter.value; font.weight: Font.DemiBold; font.pixelSize: Theme.title; color: meter.over ? Theme.warning : Theme.text } }
        Rectangle { width: parent.width; height: 6; radius: 3; color: Theme.field
            Rectangle { height: parent.height; radius: 3; color: meter.over ? Theme.warning : Theme.accent; width: Math.max(6, parent.width * Math.min(1, meter.share)); Behavior on width { NumberAnimation { duration: Theme.slow; easing.type: Theme.ease } } } }
    }
    Column {
        id: list
        width: panel.width - 8; spacing: 18
        Meter { label: qsTr("Memory"); value: Theme.bytes(Resources.memory); share: Resources.memory / (Prefs.ramLimit > 0 ? Prefs.ramLimit * 1048576 : Resources.systemMemory); over: Prefs.ramLimit > 0 && Resources.memory > Prefs.ramLimit * 1048576 }
        ASettingRow { label: qsTr("Memory limit"); ASelect { implicitWidth: 130; value: Prefs.ramLimit; options: [0, 1024, 2048, 3072, 4096, 6144, 8192, 12288, 16384].filter(m => m * 1048576 < Resources.systemMemory).map(m => ({ value: m, label: m ? m / 1024 + " GB" : qsTr("None") })); onPicked: v => Prefs.set("ramLimit", v) } }
        Meter { label: qsTr("Processor"); value: Resources.cpu.toFixed(0) + " %"; share: Resources.cpu / (Prefs.cpuLimit || 100); over: Prefs.cpuLimit > 0 && Resources.cpu > Prefs.cpuLimit }
        ASettingRow { label: qsTr("Processor limit"); ASelect { implicitWidth: 130; value: Prefs.cpuLimit; options: [0, 10, 20, 30, 50, 70].map(p => ({ value: p, label: p ? p + " %" : qsTr("None") })); onPicked: v => Prefs.set("cpuLimit", v) } }
        AText { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 5; font.pixelSize: Theme.small; color: Theme.textFaint; text: qsTr("Over a limit, background tabs are put to sleep or paused, those unused the longest or busiest first. The tab in front, sound, calls and downloads are left alone, so AETHER can still go over it.") }
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        AText { text: qsTr("Hottest tabs"); font.weight: Font.DemiBold }
        AText { visible: !panel.rows.length; text: qsTr("No web pages open in this window."); color: Theme.textFaint }
        Column {
            width: parent.width; spacing: 2
            Rows {
                id: tabRows
                rows: panel.rows
                Rectangle {
                    id: row
                    required property int index
                    readonly property var modelData: tabRows.at(index)
                    width: list.width; height: 44; radius: Theme.radiusSmall; color: over.hovered ? Theme.hover : "transparent"
                    HoverHandler { id: over }
                    TapHandler { onTapped: panel.win.tabs.setCurrent(row.modelData.id) }
                    SiteBadge { x: 6; size: 18; icon: row.modelData.icon; host: row.modelData.host; anchors.verticalCenter: parent.verticalCenter }
                    AText { x: 34; y: 4; width: parent.width - 74; text: row.modelData.title }
                    AText { x: 34; y: 22; width: parent.width - 74; font.pixelSize: Theme.small; color: Theme.textFaint; text: Theme.bytes(row.modelData.memory) + "  ·  " + row.modelData.cpu.toFixed(1) + " %" + (row.modelData.frozen ? "  ·  " + qsTr("paused") : "") }
                    IconButton { anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter } visible: !row.modelData.shown; iconName: "moon"; tip: qsTr("Put to sleep"); onClicked: { panel.win.sleepTab(row.modelData.id); Qt.callLater(panel.collect); } }
                }
            }
        }
        Row { spacing: 8
            AButton { text: qsTr("Sleep background tabs"); iconName: "moon"; onClicked: panel.win.sleepOthers() }
            AButton { text: qsTr("Details"); onClicked: panel.win.openPage("performance") }
        }
        AButton { text: qsTr("Empty the cache"); iconName: "eraser"; onClicked: { Profiles.clearCache(); panel.win.toast(qsTr("The cache is being cleared"), "good"); } }
    }
}
