// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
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
    color: Prefs.scene === "glass" && Theme.glassy ? Qt.alpha(Theme.page, 0.18) : Theme.page
    radius: Theme.glassy ? Theme.radiusSheet : 0
    clip: true
    Timer { interval: 1000; repeat: true; running: page.visible && page.win?.active === true; triggeredOnStart: true; onTriggered: if (new Date().getMinutes() !== page.now.getMinutes()) page.now = new Date() }

    Scene { id: scene; anchors.fill: parent }

    // ---- glass ------------------------------------------------------------------
    readonly property bool frosted: Theme.frosted && !["plain", "glass"].includes(Prefs.scene) && GraphicsInfo.api !== GraphicsInfo.Software
    Loader { id: frosting; active: page.frosted; sourceComponent: Frosting { sourceItem: scene } }
    component Pane: Item {
        id: pane
        property real radius: Theme.radiusLarge
        property bool hovered: false
        property var follow
        Loader {
            anchors.fill: parent
            sourceComponent: frosting.item ? glass : solid
            Component { id: glass; Frost { behind: frosting.item; radius: pane.radius; follow: [pane.follow, pane.x, pane.y, page.width, page.height]; tint: Qt.alpha(Theme.frostTint, Theme.frostTint.a * (pane.hovered ? 0.62 : 0.78)) } }
            Component { id: solid; AGlass { radius: pane.radius; hovered: pane.hovered } }
        }
    }

    // ---- what the Shield saved ------------------------------------------------------
    // An estimate for data and time, from what an average blocked request costs.
    readonly property real blocked: Shield.totals.blocked
    function span(s) { return s < 60 ? qsTr("%1 s").arg(Math.round(s)) : s < 3600 ? qsTr("%1 min").arg(Math.round(s / 60)) : qsTr("%1 h").arg((s / 3600).toFixed(1)); }
    readonly property bool roomy: width > 760
    Row {
        id: stats
        visible: Prefs.ntpStats && !page.isPrivate && page.height > 560
        x: page.roomy ? 40 : (page.width - width) / 2; y: 30; spacing: page.roomy ? 34 : 22
        Repeater {
            model: [{ color: Theme.accentText, label: page.roomy ? qsTr("Trackers and ads blocked") : qsTr("Blocked") }, { color: Theme.dark ? "#5fd0c5" : "#0b756c", label: page.roomy ? qsTr("Data saved, about") : qsTr("Data, about") }, { color: Theme.text, label: page.roomy ? qsTr("Time saved, about") : qsTr("Time, about") }]
            Column {
                id: stat
                required property var modelData
                required property int index
                spacing: 1
                AText { text: stat.index === 0 ? Theme.number(page.blocked) : stat.index === 1 ? Theme.bytes(page.blocked * 35000) : page.span(page.blocked * 0.05); font.pixelSize: page.roomy ? Theme.heading + 4 : Theme.large; font.weight: Font.Light; font.letterSpacing: -0.6; color: stat.modelData.color }
                AText { width: Math.min(implicitWidth, page.roomy ? 200 : (page.width - 90) / 3); text: stat.modelData.label; font.pixelSize: Theme.small; color: Theme.textMuted }
                TapHandler { onTapped: page.win.openPage("shield") }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
        }
    }

    // ---- content ----------------------------------------------------------------
    Flickable {
        id: flick
        anchors { fill: parent; topMargin: stats.visible ? 100 : 0 }
        contentHeight: Math.max(height, column.height + column.y + 70)
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: AScrollBar {}
        Column {
            id: column
            width: Math.min(760, parent.width - 48)
            x: (parent.width - width) / 2
            y: Math.max(24, (flick.height - height) * 0.34)
            spacing: 26
            Column {
                visible: Prefs.ntpClock || Prefs.ntpGreeting
                width: parent.width; spacing: 4
                AText { visible: Prefs.ntpClock; anchors.horizontalCenter: parent.horizontalCenter; text: Prefs.ntpClockFormat === "24" ? Qt.formatTime(page.now, "HH:mm") : Prefs.ntpClockFormat === "12" ? Qt.formatTime(page.now, "h:mm AP") : Qt.formatTime(page.now, Qt.locale().timeFormat(Locale.ShortFormat)); font.pixelSize: Math.min(96, page.width / 7); font.weight: Font.ExtraLight; font.letterSpacing: -4 }
                AText {
                    visible: Prefs.ntpGreeting || page.isPrivate
                    width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: Theme.textMuted; font.pixelSize: Theme.title
                    readonly property int hour: page.now.getHours()
                    readonly property string greeting: hour < 5 ? qsTr("Good night") : hour < 12 ? qsTr("Good morning") : hour < 18 ? qsTr("Good afternoon") : qsTr("Good evening")
                    text: page.isPrivate ? qsTr("Private: history, cookies and site data are gone when you close it") : (Prefs.userName ? greeting + ", " + Prefs.userName : greeting) + "  ·  " + page.now.toLocaleDateString(Qt.locale(), "dddd, d MMMM")
                }
            }
            Pane {
                visible: Prefs.ntpSearch
                width: Math.min(parent.width, 620); height: 58; radius: Theme.bend * 22; hovered: over.hovered
                anchors.horizontalCenter: parent.horizontalCenter; follow: [column.x, column.y, flick.contentY, flick.y]
                AIcon { x: 21; anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 18; color: Theme.accentText }
                AText { x: 54; height: parent.height; width: parent.width - 130; text: qsTr("Search with %1 or enter an address").arg(page.isPrivate && Prefs.privateEngine ? Array.from(Address.engines).find(e => e.id === Prefs.privateEngine)?.name ?? Address.engineName : Address.engineName); color: Theme.textMuted; font.pixelSize: Theme.body + 2 }
                AText { anchors { right: parent.right; rightMargin: 21 } height: parent.height; text: Shortcuts.sequence("address"); color: Theme.textFaint; font.pixelSize: Theme.small }
                HoverHandler { id: over; cursorShape: Qt.IBeamCursor }
                TapHandler { onTapped: page.win.commands.address() }
            }
            Pane { // what a private window does, and what it cannot do
                visible: page.isPrivate
                width: Math.min(parent.width, 620); height: facts.height + 40; radius: Theme.bend * 22; follow: [column.x, column.y, flick.contentY, flick.y]
                anchors.horizontalCenter: parent.horizontalCenter
                Column {
                    id: facts
                    x: 24; y: 20; width: parent.width - 48; spacing: 12
                    Repeater {
                        model: [["cookie", qsTr("Cookies and data of this window only, not even shared with other private windows")], ["shield-check", Prefs.privateStrict ? qsTr("Strict Shield: scripts of other sites are blocked") : qsTr("The Shield blocks ads and trackers as usual")],
                            ["eye-off", Prefs.privateVeil ? qsTr("Pages are hidden while you use another program") : qsTr("Pages stay visible while you use another program")], ["info", qsTr("Your network, employer or provider can still see which sites you visit")]]
                        Item { id: fact; required property var modelData; width: facts.width; height: say.height; AIcon { y: 1; name: fact.modelData[0]; size: 16; color: Theme.accentText } AText { id: say; x: 30; width: parent.width - 30; text: fact.modelData[1]; wrapMode: Text.Wrap; maximumLineCount: 3; color: Theme.textMuted } }
                    }
                    Row { spacing: 8; topPadding: 4
                        AButton { text: qsTr("New identity"); iconName: "venetian-mask"; onClicked: page.win.commands.newIdentity() }
                        AButton { text: qsTr("Options"); iconName: "sliders-horizontal"; onClicked: page.win.openPage("settings/privacy") } }
                }
            }
            Pane { // sites, in one card
                visible: Prefs.ntpSites && !page.isPrivate && tiles.sites.length > 0
                width: tiles.width + 28; height: tiles.height + 26; radius: Theme.bend * 26
                anchors.horizontalCenter: parent.horizontalCenter; follow: [column.x, column.y, flick.contentY, flick.y]
                Grid {
                    id: tiles
                    x: 14; y: 15
                    readonly property var marks: Library.bookmarksRevision, page.win ? Library.bookmarks(page.win.tabs.workspace).slice(0, Prefs.ntpSitesCount) : []
                    readonly property var sites: marks.length ? marks : (Library.historyRevision, Library.topSites(Prefs.ntpSitesCount))
                    columns: Math.max(1, Math.min(6, sites.length, Math.floor((column.width - 28) / 108)))
                    Rows {
                        id: siteRows
                        rows: tiles.sites
                        AbstractButton {
                            id: site
                            required property int index
                            readonly property var modelData: siteRows.at(index)
                            width: 108; height: 92
                            hoverEnabled: true
                            Accessible.name: modelData.title
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            onClicked: page.win.go(modelData.url)
                            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: page.win.openTab(site.modelData.url, true) }
                            background: null
                            contentItem: Item {
                                Rectangle {
                                    width: 54; height: 54; radius: Theme.bend * 17; anchors.horizontalCenter: parent.horizontalCenter
                                    color: site.hovered ? Theme.pressed : Theme.field; border.color: site.hovered ? Theme.lineStrong : Theme.line
                                    y: site.hovered ? 0 : 3; Behavior on y { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
                                    SiteBadge { size: 27; host: site.modelData.host.replace(/^www\./, ""); anchors.centerIn: parent }
                                    AFocusRing { target: site }
                                }
                                AText { width: parent.width - 10; x: 5; y: 64; horizontalAlignment: Text.AlignHCenter; text: site.modelData.title || site.modelData.host; font.pixelSize: Theme.small; color: site.hovered ? Theme.text : Theme.textMuted }
                            }
                        }
                    }
                }
            }
            Pane { // unread pages
                id: later
                readonly property var pages: Library.readingRevision, Library.reading().filter(r => !r.done).slice(0, 3)
                visible: Prefs.ntpReading && !page.isPrivate && pages.length > 0
                width: Math.min(parent.width, 620); height: list.height + 20; radius: Theme.bend * 22; follow: [column.x, column.y, flick.contentY, flick.y]
                anchors.horizontalCenter: parent.horizontalCenter
                Column {
                    id: list
                    x: 8; y: 10; width: parent.width - 16
                    SectionLabel { x: 12; height: 26; text: qsTr("Reading list") }
                    Repeater {
                        model: later.pages
                        LinkRow { required property var modelData; win: page.win; url: modelData.url; title: modelData.title; onOpened: Library.setReadingDone(modelData.url, true) }
                    }
                }
            }
        }
    }

    // ---- to change it all -------------------------------------------------------------
    AbstractButton {
        id: change
        anchors { right: parent.right; bottom: parent.bottom; margins: 20 }
        width: 40; height: 40; hoverEnabled: true
        Accessible.name: qsTr("Customise this page")
        onClicked: options.opened ? options.close() : options.open()
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Pane { radius: 20; hovered: change.hovered; follow: [change.x, change.y]; AFocusRing { target: change } }
        contentItem: Item { AIcon { anchors.centerIn: parent; name: "sliders-horizontal"; size: 17; color: change.hovered || options.opened ? Theme.accentText : Theme.text } }
        ATooltip { visible: change.hovered && !options.opened; text: qsTr("Customise this page") }
    }
    APopup {
        id: options
        transformOrigin: Popup.BottomRight
        parent: page
        width: Math.min(360, page.width - 24); height: Math.min(page.height - 90, 640)
        x: page.width - width - 16; y: page.height - height - 70; padding: 16
        contentItem: Flickable {
            clip: true; contentHeight: inside.height; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AScrollBar { implicitWidth: 6; padding: 1 }
            Loader {
                id: inside
                width: parent.width - 4; active: options.visible
                sourceComponent: Column {
                    spacing: 8
                    AText { text: qsTr("Customise"); font.pixelSize: Theme.title; font.weight: Font.DemiBold; bottomPadding: 6 }
                    SceneOptions { width: parent.width }
                    SwitchRow { label: qsTr("Clock"); pref: "ntpClock" }
                    SwitchRow { label: qsTr("Greeting and date"); pref: "ntpGreeting" }
                    SwitchRow { label: qsTr("What the Shield saved"); pref: "ntpStats" }
                    SwitchRow { label: qsTr("Search field"); pref: "ntpSearch" }
                    SwitchRow { label: qsTr("Sites"); pref: "ntpSites" }
                    SwitchRow { label: qsTr("Reading list"); pref: "ntpReading" }
                    AButton { width: parent.width; text: qsTr("More about looks"); iconName: "palette"; onClicked: { options.close(); page.win.openPage("settings/appearance"); } }
                }
            }
        }
    }
}
