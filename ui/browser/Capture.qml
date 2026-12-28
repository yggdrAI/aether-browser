// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.Core
import Aether.UI

// Pictures of a page: an area that is drawn with the mouse, or all of it.
Item {
    id: shot
    required property var win
    property var tab: null
    property var picture: null            // frozen while the area is chosen
    property bool busy: false
    readonly property rect area: Qt.rect(Math.min(sel.x0, sel.x1), Math.min(sel.y0, sel.y1), Math.abs(sel.x1 - sel.x0), Math.abs(sel.y1 - sel.y0))
    visible: !!picture
    function area_() {
        tab = win.currentTab;
        const item = tab?.view ?? tab;
        if (!item || busy) return;
        busy = true;
        if (!item.grabToImage(r => { busy = false; sel.reset(); picture = r; shot.forceActiveFocus(); })) busy = false;
    }
    // The engine lays the page out at its full height for a moment.
    function whole() {
        tab = win.currentTab;
        const view = tab?.view;
        if (!view || busy) return;
        busy = true;
        tab.evaluate("Math.max(document.documentElement.scrollHeight,document.body?.scrollHeight??0)", height => stretch(view, Math.ceil(height * view.zoomFactor)));
    }
    function stretch(view, wants) {
        const most = Math.floor(15000 / Screen.devicePixelRatio);
        view.parent.anchors.fill = undefined;
        view.parent.width = tab.width;
        view.parent.height = Math.max(tab.height, Math.min(most, wants));
        settle.view = view; settle.cut = wants > most;
        settle.restart();
    }
    Timer {
        id: settle
        property var view
        property bool cut
        interval: 900
        onTriggered: {
            const done = () => { shot.busy = false; if (view?.parent && shot.tab) view.parent.anchors.fill = shot.tab; };
            if (!view || !shot.tab) { shot.busy = false; return; }
            if (!view.grabToImage(r => { shot.keep(r.image, Qt.rect(0, 0, 0, 0)); if (cut) shot.win.toast(qsTr("The page is very long; the picture ends early"), "info"); done(); })) done();
        }
    }
    function keep(image, part) {
        const path = App.savePicture(image, part, tab?.title ?? "");
        if (!path) { win.toast(qsTr("The picture could not be saved in the download folder"), "warning"); return; }
        win.toast(qsTr("Picture saved"), "good", qsTr("Open"), () => App.openFile(path));
    }
    function finish(copy) {
        const p = picture, scale = p.image.width ? p.image.width / width : Screen.devicePixelRatio, a = area;
        picture = null;
        const part = a.width > 4 && a.height > 4 ? Qt.rect(a.x * scale, a.y * scale, a.width * scale, a.height * scale) : Qt.rect(0, 0, 0, 0);
        if (copy) { App.copyPicture(p.image, part); win.toast(qsTr("Picture copied"), "good"); } else keep(p.image, part);
        win.focusPage();
    }
    Keys.onEscapePressed: { picture = null; win.focusPage(); }
    Keys.onReturnPressed: finish(false)
    Image { anchors.fill: parent; source: shot.picture?.url ?? "" }
    component Shade: Rectangle { color: Theme.scrim }
    Shade { width: parent.width; height: shot.area.height ? shot.area.y : parent.height }
    Shade { y: shot.area.y + shot.area.height; width: parent.width; height: shot.area.height ? parent.height - y : 0 }
    Shade { y: shot.area.y; width: shot.area.x; height: shot.area.height }
    Shade { x: shot.area.x + shot.area.width; y: shot.area.y; width: parent.width - x; height: shot.area.height }
    Rectangle { visible: shot.area.width > 0; x: shot.area.x; y: shot.area.y; width: shot.area.width; height: shot.area.height; color: "transparent"; border { width: 2; color: Theme.accent } }
    MouseArea {
        id: sel
        property real x0: 0
        property real y0: 0
        property real x1: 0
        property real y1: 0
        function reset() { x0 = x1 = y0 = y1 = 0; }
        anchors.fill: parent; cursorShape: Qt.CrossCursor
        onPressed: m => { x0 = x1 = m.x; y0 = y1 = m.y; }
        onPositionChanged: m => { x1 = Math.max(0, Math.min(width, m.x)); y1 = Math.max(0, Math.min(height, m.y)); }
    }
    Rectangle {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 24 }
        width: bar.width + 20; height: 52; radius: Theme.radius + 5; color: Theme.raised; border.color: Theme.lineStrong
        Row {
            id: bar
            anchors.centerIn: parent; spacing: 8
            AText { height: 34; leftPadding: 8; rightPadding: 8; color: Theme.textMuted; text: shot.area.width > 4 ? Math.round(shot.area.width) + " × " + Math.round(shot.area.height) : qsTr("Drag over an area, or take all you see") }
            AButton { text: qsTr("Copy"); iconName: "copy"; onClicked: shot.finish(true) }
            AButton { text: qsTr("Save picture"); kind: "primary"; iconName: "save"; onClicked: shot.finish(false) }
            IconButton { iconName: "x"; tip: qsTr("Cancel"); onClicked: { shot.picture = null; shot.win.focusPage(); } }
        }
    }
}
