// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes
import Aether.Core
import Aether.UI

// An empty tab: a horizon, the time, and the way on. Made from local data only.
Rectangle {
    id: page
    property string title: qsTr("New tab")
    property var tab
    readonly property var win: tab?.win
    readonly property bool isPrivate: tab?.ephemeral ?? false
    property date now: new Date()
    color: Theme.page
    clip: true
    Timer { interval: 1000; repeat: true; running: page.visible && page.win?.active === true; triggeredOnStart: true; onTriggered: if (new Date().getMinutes() !== page.now.getMinutes()) page.now = new Date() }

    // ---- scene ---------------------------------------------------------------
    // The edge of a planet with light behind it, or a wide dawn. Drawn once.
    Item {
        anchors.fill: parent
        visible: Prefs.scene !== "plain"
        readonly property bool horizon: Prefs.scene === "horizon"
        Glow { anchors.horizontalCenter: parent.horizontalCenter; y: page.height * (parent.horizon ? 0.80 : 0.72) - height / 2; width: page.width * 1.5; height: parent.horizon ? 640 : 900; color: Qt.alpha(Theme.accent, Theme.dark ? 0.42 : 0.26) }
        Glow { anchors.horizontalCenter: parent.horizontalCenter; anchors.horizontalCenterOffset: page.width * 0.22; y: page.height * 0.84 - height / 2; width: page.width; height: 520; color: Qt.alpha(Theme.accentCool, Theme.dark ? 0.26 : 0.2) }
        Shape {
            id: arc
            visible: parent.horizon
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            readonly property real reach: Math.max(page.width, 900) * 1.25
            ShapePath {
                strokeColor: Qt.alpha(Qt.lighter(Theme.accent, 1.5), Theme.dark ? 0.75 : 0.5); strokeWidth: 1.4
                fillGradient: LinearGradient {
                    y1: page.height * 0.815; y2: page.height
                    GradientStop { position: 0; color: Theme.dark ? Qt.darker(Theme.page, 1.35) : Qt.lighter(Theme.page, 1.02) }
                    GradientStop { position: 1; color: Theme.page }
                }
                PathAngleArc { centerX: page.width / 2; centerY: page.height * 0.815 + arc.reach; radiusX: arc.reach; radiusY: arc.reach; startAngle: 180; sweepAngle: 180 }
            }
        }
        Image { anchors.fill: parent; visible: !Theme.strong; source: "qrc:/grain.png"; fillMode: Image.Tile; opacity: Theme.dark ? 0.7 : 0.4 }
    }

    // ---- content ----------------------------------------------------------------
    Flickable {
        anchors.fill: parent
        contentHeight: Math.max(height, column.height + column.y + 40)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AScrollBar {}
        Column {
            id: column
            width: Math.min(720, parent.width - 64)
            x: (parent.width - width) / 2
            y: Math.max(36, page.height * 0.15)
            spacing: 30
            Column {
                width: parent.width; spacing: 4
                AText { anchors.horizontalCenter: parent.horizontalCenter; text: Qt.formatTime(page.now, Qt.locale().timeFormat(Locale.ShortFormat)); font.pixelSize: Math.min(92, page.width / 7); font.weight: Font.ExtraLight; font.letterSpacing: -4 }
                AText {
                    anchors.horizontalCenter: parent.horizontalCenter; color: Theme.textMuted; font.pixelSize: Theme.title
                    readonly property int hour: page.now.getHours()
                    readonly property string greeting: hour < 5 ? qsTr("Good night") : hour < 12 ? qsTr("Good morning") : hour < 18 ? qsTr("Good afternoon") : qsTr("Good evening")
                    text: page.isPrivate ? qsTr("Private: history, cookies and site data are gone when you close it") : (Prefs.userName ? greeting + ", " + Prefs.userName : greeting) + "  ·  " + page.now.toLocaleDateString(Qt.locale(), "dddd, d MMMM")
                }
            }
            AGlass {
                width: Math.min(parent.width, 600); height: 56; radius: Theme.bend * 20; hovered: over.hovered
                anchors.horizontalCenter: parent.horizontalCenter
                AIcon { x: 20; anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 18; color: Theme.accentText }
                AText { x: 52; height: parent.height; width: parent.width - 130; text: qsTr("Search with %1 or enter an address").arg(Address.engineName); color: Theme.textMuted; font.pixelSize: Theme.body + 2 }
                AText { anchors { right: parent.right; rightMargin: 20 } height: parent.height; text: Shortcuts.sequence("address"); color: Theme.textFaint; font.pixelSize: Theme.small }
                HoverHandler { id: over; cursorShape: Qt.IBeamCursor }
                TapHandler { onTapped: page.win.commands.address() }
            }
            Grid {
                id: tiles
                visible: !page.isPrivate && sites.length > 0
                anchors.horizontalCenter: parent.horizontalCenter
                readonly property var marks: Library.bookmarksRevision, page.win ? Library.bookmarks(page.win.tabs.workspace).slice(0, 12) : []
                readonly property var sites: marks.length ? marks : (Library.historyRevision, Library.topSites(6))
                columns: Math.max(1, Math.min(6, sites.length, Math.floor(column.width / 112)))
                Repeater {
                    model: tiles.sites
                    AbstractButton {
                        id: site
                        required property var modelData
                        width: 112; height: 100
                        hoverEnabled: true
                        Accessible.name: modelData.title
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        onClicked: page.win.go(modelData.url)
                        TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: page.win.openTab(site.modelData.url, true) }
                        background: null
                        contentItem: Item {
                            AGlass {
                                width: 58; height: 58; radius: Theme.bend * 18; hovered: site.hovered; anchors.horizontalCenter: parent.horizontalCenter
                                y: site.hovered ? 2 : 5; Behavior on y { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
                                SiteBadge { size: 28; host: site.modelData.host.replace(/^www\./, ""); anchors.centerIn: parent }
                                AFocusRing { target: site }
                            }
                            AText { width: parent.width - 10; x: 5; y: 72; horizontalAlignment: Text.AlignHCenter; text: site.modelData.title || site.modelData.host; font.pixelSize: Theme.small; color: site.hovered ? Theme.text : Theme.textMuted }
                        }
                    }
                }
            }
            Column { // unread pages
                id: later
                readonly property var pages: Library.readingRevision, Library.reading().filter(r => !r.done).slice(0, 3)
                visible: !page.isPrivate && pages.length > 0
                width: Math.min(parent.width, 600); anchors.horizontalCenter: parent.horizontalCenter; spacing: 2
                SectionLabel { x: 12; height: 26; text: qsTr("Reading list") }
                Repeater {
                    model: later.pages
                    LinkRow { required property var modelData; win: page.win; url: modelData.url; title: modelData.title; onOpened: Library.setReadingDone(modelData.url, true) }
                }
            }
        }
    }
    // One quiet line of facts, on the ground below the horizon.
    Row {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 26 }
        visible: page.height > 620; spacing: 26
        component Fact: AbstractButton {
            id: fact
            property string iconName
            hoverEnabled: true; implicitWidth: line.width; implicitHeight: 24
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            background: AFocusRing { target: fact }
            contentItem: Item { Row { id: line; spacing: 8; height: parent.height
                AIcon { name: fact.iconName; size: 14; color: fact.hovered ? Theme.accentText : Theme.textFaint; anchors.verticalCenter: parent.verticalCenter }
                AText { text: fact.text; height: parent.height; font.pixelSize: Theme.small; color: fact.hovered ? Theme.text : Theme.textMuted } } }
        }
        Fact { iconName: "shield-check"; text: Shield.session.blocked > 0 ? qsTr("%1 requests blocked since the start").arg(Theme.number(Shield.session.blocked)) : FilterLists.ruleCount ? qsTr("Shield is on, %1 rules").arg(Theme.number(FilterLists.ruleCount)) : qsTr("Shield is on"); onClicked: page.win.openPage("shield") }
        Fact { visible: Resources.memory > 0; iconName: "gauge"; text: qsTr("%1 in use").arg(Theme.bytes(Resources.memory)); onClicked: page.win.openPage("performance") }
        Fact { iconName: "palette"; text: qsTr("Appearance"); onClicked: page.win.openPage("settings/appearance") }
    }
}
