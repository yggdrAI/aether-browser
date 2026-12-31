// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("Downloads")
    lead: LibrarySections { host: page }
    note: Prefs.downloadDir
    actions: [ AButton { text: qsTr("Clear list"); iconName: "trash-2"; enabled: Downloads.count > 0; onClicked: Downloads.clearFinished() } ]
    property string kind: ""
    readonly property var endings: ({ document: ["pdf", "doc", "docx", "odt", "ods", "odp", "xls", "xlsx", "ppt", "pptx", "txt", "md", "csv", "epub", "html"], image: ["png", "jpg", "jpeg", "gif", "webp", "svg", "avif", "bmp", "ico"],
        media: ["mp4", "mkv", "webm", "mov", "mp3", "flac", "ogg", "opus", "wav", "m4a"], archive: ["zip", "gz", "xz", "zst", "bz2", "7z", "rar", "tar", "iso"] })
    function kindOf(name) { const end = name.toLowerCase().split(".").pop(); for (const k in endings) if (endings[k].includes(end)) return k; return "other"; }
    readonly property var icons: ({ document: "file", image: "image", media: "film", archive: "hard-drive", other: "file-code" })
    ASegments {
        visible: Downloads.count > 0; width: Math.min(implicitWidth, parent.width); value: page.kind; onPicked: v => page.kind = v
        options: [{ value: "", label: qsTr("All") }, { value: "document", label: qsTr("Documents"), icon: page.icons.document }, { value: "image", label: qsTr("Pictures"), icon: page.icons.image }, { value: "media", label: qsTr("Audio and video"), icon: page.icons.media }, { value: "archive", label: qsTr("Archives"), icon: page.icons.archive }, { value: "other", label: qsTr("Other"), icon: page.icons.other }]
    }
    EmptyState { visible: Downloads.count === 0; iconName: "download"; text: qsTr("No downloads") }
    Column {
        width: parent.width; spacing: 8
        Repeater {
            model: Downloads
            AGlass {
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
                readonly property string kind: page.kindOf(name)
                visible: !page.kind || page.kind === kind
                width: parent.width; height: unsafe ? 98 : 70
                radius: Theme.radius + 4; border.color: unsafe ? Qt.alpha(Theme.warning, 0.5) : Theme.line
                AIcon { x: 16; y: 23; size: 20; name: item.unsafe ? "shield-alert" : item.status === "done" ? page.icons[item.kind] : item.running ? "download" : "circle-x"; color: item.unsafe ? Theme.warning : item.running ? Theme.accentText : Theme.textMuted }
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
