// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("Downloads")
    note: Prefs.downloadDir
    actions: [ AButton { text: qsTr("Clear list"); iconName: "trash-2"; enabled: Downloads.count > 0; onClicked: Downloads.clearFinished() } ]
    EmptyState { visible: Downloads.count === 0; iconName: "download"; text: qsTr("No downloads") }
    Column {
        width: parent.width; spacing: 8
        Repeater {
            model: Downloads
            Rectangle {
                id: item
                required property int downloadId
                required property string name
                required property url url
                required property string status
                required property real received
                required property real total
                required property real speed
                required property string warning
                required property string error
                required property bool exists
                readonly property bool running: status === "running" || status === "paused"
                readonly property bool unsafe: status === "unconfirmed"
                width: parent.width; height: unsafe ? 96 : 66
                radius: Theme.radius + 2; color: Theme.card; border.color: unsafe ? Qt.alpha(Theme.warning, 0.5) : Theme.line
                AIcon { x: 16; y: 23; size: 20; name: item.unsafe ? "shield-alert" : item.status === "done" ? "file" : item.running ? "download" : "circle-x"; color: item.unsafe ? Theme.warning : item.running ? Theme.accentText : Theme.textMuted }
                Column {
                    x: 52; y: 13; width: parent.width - x - buttons.width - 20; spacing: 4
                    AText { width: parent.width; text: item.name; font.weight: Font.Medium; font.strikeout: item.status === "done" && !item.exists }
                    AText {
                        width: parent.width; font.pixelSize: Theme.small; color: Theme.textFaint
                        text: Theme.bareHost(item.url) + "  ·  " + (item.running ? (item.total > 0 ? qsTr("%1 of %2").arg(Theme.bytes(item.received)).arg(Theme.bytes(item.total)) : Theme.bytes(item.received)) + (item.status === "paused" ? qsTr("  ·  paused") : item.speed > 0 ? "  ·  " + Theme.bytes(item.speed) + "/s" : "")
                            : item.status === "failed" ? qsTr("Failed: %1").arg(item.error || qsTr("interrupted")) : item.status === "cancelled" ? qsTr("Cancelled") : item.status === "done" && !item.exists ? qsTr("Moved or deleted") : Theme.bytes(item.total))
                    }
                    AText { width: parent.width; visible: item.unsafe; text: item.warning + " " + qsTr("Keep it only if you trust the source."); font.pixelSize: Theme.small; color: Theme.warning }
                }
                Rectangle { visible: item.running; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 14; rightMargin: 14; bottomMargin: 1 } height: 2; radius: 1; color: Theme.pressed
                    Rectangle { height: parent.height; radius: 1; color: Theme.accent; width: parent.width * (item.total > 0 ? item.received / item.total : 0) } }
                Row {
                    id: buttons
                    anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } spacing: 6
                    AButton { visible: item.unsafe; text: qsTr("Delete"); onClicked: Downloads.discard(item.downloadId) }
                    AButton { visible: item.unsafe; text: qsTr("Keep"); kind: "danger"; onClicked: Downloads.keep(item.downloadId) }
                    IconButton { visible: item.status === "running"; iconName: "pause"; tip: qsTr("Pause"); onClicked: Downloads.pause(item.downloadId) }
                    IconButton { visible: item.status === "paused"; iconName: "play"; tip: qsTr("Resume"); onClicked: Downloads.resume(item.downloadId) }
                    IconButton { visible: item.running; iconName: "x"; tip: qsTr("Cancel"); onClicked: Downloads.cancel(item.downloadId) }
                    IconButton { visible: item.status === "done" && item.exists; iconName: "external-link"; tip: qsTr("Open"); onClicked: Downloads.open(item.downloadId) }
                    IconButton { visible: item.status === "done" && item.exists; iconName: "folder-open"; tip: qsTr("Show in folder"); onClicked: Downloads.showInFolder(item.downloadId) }
                    IconButton { visible: (item.status === "failed" || item.status === "cancelled") && /^https?:/.test(String(item.url)); iconName: "rotate-cw"; tip: qsTr("Try again"); onClicked: { const u = item.url; Downloads.removeEntry(item.downloadId); page.win.openTab(u); } }
                    IconButton { visible: !item.running && !item.unsafe; iconName: "x"; tip: qsTr("Remove from the list"); onClicked: Downloads.removeEntry(item.downloadId) }
                }
            }
        }
    }
}
