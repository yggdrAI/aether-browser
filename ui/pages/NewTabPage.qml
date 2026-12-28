// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes
import Aether.Core
import Aether.UI

// The dashboard of an empty tab. All of it is made from local data.
Rectangle {
    id: page
    property string title: qsTr("New tab")
    property var tab
    readonly property var win: tab?.win
    readonly property bool isPrivate: tab?.ephemeral ?? false
    property date now: new Date()
    color: Theme.page
    Timer { interval: 1000; repeat: true; running: page.visible && page.win?.active === true; triggeredOnStart: true; onTriggered: if (new Date().getMinutes() !== page.now.getMinutes()) page.now = new Date() }

    // One soft light behind the clock, drawn once.
    Shape {
        width: 900; height: 520; anchors.horizontalCenter: parent.horizontalCenter; y: -200
        ShapePath {
            strokeWidth: 0; strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: 450; centerY: 260; centerRadius: 300; focalX: 450; focalY: 260
                GradientStop { position: 0; color: Qt.alpha(Theme.accent, Theme.dark ? 0.22 : 0.16) }
                GradientStop { position: 0.55; color: Qt.alpha(Theme.accentCool, 0.05) }
                GradientStop { position: 1; color: Qt.alpha(Theme.accentCool, 0) }
            }
            startX: 0; startY: 0
            PathLine { x: 900; y: 0 } PathLine { x: 900; y: 520 } PathLine { x: 0; y: 520 } PathLine { x: 0; y: 0 }
        }
    }
    Flickable {
        anchors.fill: parent
        contentHeight: column.height + column.y + 40
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        Column {
            id: column
            width: Math.min(760, parent.width - 64)
            x: (parent.width - width) / 2
            y: Math.max(40, page.height * 0.13)
            spacing: Theme.gap5
            Column {
                width: parent.width; spacing: 2
                AText { anchors.horizontalCenter: parent.horizontalCenter; text: Qt.formatTime(page.now, Qt.locale().timeFormat(Locale.ShortFormat)); font.pixelSize: 64; font.weight: Font.Light; font.letterSpacing: -2 }
                AText {
                    anchors.horizontalCenter: parent.horizontalCenter; color: Theme.textMuted; font.pixelSize: 15
                    readonly property int hour: page.now.getHours()
                    readonly property string greeting: hour < 5 ? qsTr("Good night") : hour < 12 ? qsTr("Good morning") : hour < 18 ? qsTr("Good afternoon") : qsTr("Good evening")
                    text: page.isPrivate ? qsTr("Private: history, cookies and site data are gone when you close it") : (Prefs.userName ? greeting + ", " + Prefs.userName : greeting) + "  ·  " + page.now.toLocaleDateString(Qt.locale(), "dddd, d MMMM")
                }
            }
            Rectangle {
                width: Math.min(parent.width, 600); height: 50; radius: 16
                anchors.horizontalCenter: parent.horizontalCenter
                color: Theme.card; border.color: Theme.lineStrong
                AIcon { x: 18; anchors.verticalCenter: parent.verticalCenter; name: "search" }
                AText { x: 48; height: parent.height; text: qsTr("Search with %1 or enter an address").arg(Address.engineName); color: Theme.textFaint; font.pixelSize: 14 }
                AText { anchors { right: parent.right; rightMargin: 18 } height: parent.height; text: Shortcuts.sequence("address"); color: Theme.textFaint; font.pixelSize: Theme.tiny }
                HoverHandler { cursorShape: Qt.IBeamCursor }
                TapHandler { onTapped: page.win.commands.address() }
            }
            Flow {
                id: tiles
                visible: !page.isPrivate
                width: parent.width
                readonly property var marks: Library.bookmarksRevision, page.win ? Library.bookmarks(page.win.tabs.workspace).slice(0, 12) : []
                readonly property var sites: marks.length ? marks : Library.topSites(6)
                readonly property int per: Math.max(3, Math.floor((width + 10) / 124))
                spacing: 10
                Repeater {
                    model: tiles.sites
                    AbstractButton {
                        id: site
                        required property var modelData
                        width: (tiles.width - 10 * (tiles.per - 1)) / tiles.per; height: 92
                        hoverEnabled: true
                        Accessible.name: modelData.title
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        onClicked: page.win.go(modelData.url)
                        TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: page.win.openTab(site.modelData.url, true) }
                        background: Rectangle { radius: 14; color: site.hovered ? Theme.raised : Theme.card; border.color: site.hovered ? Theme.accentLine : Theme.line; Behavior on border.color { ColorAnimation { duration: Theme.fast } } AFocusRing { target: site; radius: 16 } }
                        contentItem: Item {
                            SiteBadge { size: 30; host: site.modelData.host.replace(/^www\./, ""); anchors.horizontalCenter: parent.horizontalCenter; y: 12 }
                            AText { width: parent.width - 16; x: 8; y: 54; horizontalAlignment: Text.AlignHCenter; text: site.modelData.title || site.modelData.host; font.pixelSize: Theme.small; color: Theme.textMuted }
                        }
                    }
                }
            }
            Row {
                width: parent.width; spacing: Theme.gap3
                readonly property real cell: (width - 2 * spacing) / 3
                StatTile { width: parent.cell; iconName: "shield-check"; label: qsTr("Blocked this session"); value: Theme.number(Shield.session.blocked); note: qsTr("%1 in total").arg(Theme.number(Shield.totals.blocked)); TapHandler { onTapped: page.win.openPage("shield") } }
                StatTile { width: parent.cell; iconName: "list-filter"; label: qsTr("Filter rules"); value: Theme.number(FilterLists.ruleCount); note: FilterLists.busy ? qsTr("Updating…") : FilterLists.ruleCount ? qsTr("Updated %1").arg(FilterLists.lastUpdate.toLocaleDateString(Qt.locale(), Locale.ShortFormat)) : qsTr("Lists not downloaded yet"); TapHandler { onTapped: page.win.openPage("shield/lists") } }
                StatTile { width: parent.cell; iconName: "memory-stick"; label: qsTr("Memory in use"); value: Resources.memory > 0 ? Theme.bytes(Resources.memory) : "–"; note: qsTr("of %1").arg(Theme.bytes(Resources.systemMemory)); TapHandler { onTapped: page.win.openPage("performance") } }
            }
        }
    }
}
