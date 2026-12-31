// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// Bookmarks of the workspace in a row; what does not fit is behind the arrow.
Item {
    id: bar
    required property var win
    readonly property var all: Library.bookmarksRevision, Library.bookmarks(win.tabs.workspace)
    // How many fit, from the width of their names.
    readonly property int fits: {
        let used = 0;
        for (let i = 0; i < all.length; ++i) {
            used += Math.min(170, Math.ceil(metrics.advanceWidth(all[i].title || all[i].host)) + 42) + 2;
            if (used > row.width) return i;
        }
        return all.length;
    }
    height: 34
    FontMetrics { id: metrics; font.family: Theme.sans; font.pixelSize: Theme.small }
    AText { visible: !bar.all.length; x: 16; height: 30; font.pixelSize: Theme.small; color: Theme.textFaint; text: qsTr("Bookmarks appear here. %1 keeps the page you are on.").arg(Shortcuts.sequence("bookmark")) }
    Row {
        id: row
        x: 10; height: 30; width: parent.width - 20 - 36; spacing: 2
        Rows {
            id: marks
            rows: bar.all.slice(0, bar.fits)
            AbstractButton {
                id: mark
                required property int index
                readonly property var modelData: marks.at(index)
                width: Math.min(170, Math.ceil(name.implicitWidth) + 42); height: 30; hoverEnabled: true
                text: modelData.title || modelData.host
                Accessible.name: text
                onClicked: bar.win.go(modelData.url)
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: bar.win.openTab(mark.modelData.url, true) }
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => bar.menu(mark, p.position) }
                background: Rectangle { radius: Theme.radiusSmall; color: mark.down ? Theme.pressed : mark.hovered ? Theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: Theme.fast } } AFocusRing { target: mark } }
                contentItem: Item {
                    SiteBadge { x: 9; size: 16; anchors.verticalCenter: parent.verticalCenter; host: mark.modelData.host.replace(/^www\./, "") }
                    AText { id: name; x: 32; width: parent.width - x - 8; height: parent.height; text: mark.text; font.pixelSize: Theme.small; color: mark.hovered ? Theme.text : Theme.textMuted }
                }
                ATooltip { visible: mark.hovered; delay: 800; text: mark.text + "\n" + mark.modelData.url }
            }
        }
    }
    IconButton {
        id: more
        visible: bar.fits < bar.all.length; anchors { right: parent.right; rightMargin: 10 } height: 30; iconName: "chevron-down"; tip: qsTr("%1 more").arg(bar.all.length - bar.fits)
        onClicked: bar.win.popUp(more, more.width - 248, more.height + 4, bar.all.slice(bar.fits, bar.fits + 14).map(b => ({ text: b.title || b.host, icon: "bookmark", run: () => bar.win.go(b.url) })).concat([null, { text: qsTr("All bookmarks"), icon: "library", run: () => bar.win.openPage("bookmarks") }]))
    }
    function menu(item, at) {
        const b = item.modelData;
        win.popUp(item, at.x, at.y, [
            { text: qsTr("Open in new tab"), icon: "plus", run: () => win.openTab(b.url) },
            win.isPrivate ? undefined : { text: qsTr("Open in private window"), icon: "venetian-mask", run: () => App.openWindow(true, "", b.url) },
            { text: qsTr("Open in split view"), icon: "columns-2", run: () => win.splitWith(win.openTab(b.url, true)) },
            { text: qsTr("Copy the address"), icon: "copy", run: () => App.copyText(b.url) }, null,
            { text: qsTr("Edit bookmarks"), icon: "pencil", run: () => win.openPage("bookmarks") },
            { text: qsTr("Delete"), icon: "trash-2", danger: true, run: () => { Library.removeBookmark(b.url, b.workspace); win.toast(qsTr("Bookmark deleted"), "info", qsTr("Undo"), () => Library.addBookmark(b.url, b.title, b.workspace)); } }, null,
            { text: qsTr("Bar only on new tabs"), icon: "layout-grid", checked: Prefs.bookmarksBar === "newtab", run: () => Prefs.set("bookmarksBar", Prefs.bookmarksBar === "newtab" ? "always" : "newtab") },
            { text: qsTr("Hide the bar"), icon: "eye-off", run: () => Prefs.set("bookmarksBar", "never") }]);
    }
}
