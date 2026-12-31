// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// Workspace, a choice of panels (tabs, bookmarks, reading list, history,
// downloads), and a dock with the pages the user wants at hand.
Item {
    id: side
    required property var win
    readonly property bool onTop: Prefs.tabLayout === "top" // the tabs are elsewhere: a slim rail stays, or nothing
    readonly property bool compact: onTop || (win.cramped ? !win.sidebarWanted : Prefs.sidebarCollapsed)
    readonly property bool gone: onTop && Prefs.sidebarCollapsed
    property string panel: "tabs"
    readonly property int inset: compact ? 10 : 12
    readonly property real wanted: gone ? 8 : compact ? 60 : win.cramped ? 250 : Prefs.sidebarWidth
    readonly property bool resizing: grip.active
    width: wanted
    Behavior on width { enabled: !grip.active; NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
    onCompactChanged: if (compact) panel = "tabs"
    HoverHandler { onHoveredChanged: if (hovered) side.win.currentTab?.snap() } // so its preview is fresh

    // ---- workspace ----------------------------------------------------------
    AbstractButton {
        id: head
        visible: !side.gone
        x: side.inset; y: 8; width: parent.width - 2 * x - (fold.visible ? 38 : 0); height: 40
        hoverEnabled: true
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Accessible.name: qsTr("Workspace: %1").arg(side.win.space.name)
        onClicked: side.win.isPrivate ? undefined : side.win.showSpaceMenu(head)
        background: Rectangle { radius: Theme.radius; color: head.hovered && !side.win.isPrivate ? Theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: Theme.fast } } AFocusRing { target: head } }
        contentItem: Item {
            Rectangle {
                id: badge
                width: 28; height: 28; radius: 9; x: side.compact ? (parent.width - width) / 2 : 5; anchors.verticalCenter: parent.verticalCenter
                gradient: Gradient { GradientStop { position: 0; color: Qt.lighter(Theme.accent, 1.22) } GradientStop { position: 1; color: Qt.darker(Theme.accentCool, 1.12) } }
                Behavior on scale { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
                scale: head.down ? 0.92 : 1
                AIcon { anchors.centerIn: parent; size: 15; color: Theme.accentInk; name: side.win.isPrivate ? "venetian-mask" : side.win.space.icon ?? "globe" }
            }
            Column {
                visible: !side.compact
                anchors { left: badge.right; leftMargin: 11; right: arrow.left; verticalCenter: parent.verticalCenter }
                AText { width: parent.width; text: side.win.isPrivate ? qsTr("Private window") : side.win.space.name ?? ""; font.weight: Font.DemiBold; font.pixelSize: Theme.body + 1 }
                AText {
                    width: parent.width; visible: text !== ""; font.pixelSize: Theme.tiny; color: Theme.textFaint
                    text: side.win.isPrivate ? qsTr("Nothing is kept") : side.win.space.ephemeral ? qsTr("Forgotten on exit") : side.win.profileName !== "default" ? qsTr("Profile: %1").arg(side.win.profileName) : ""
                }
            }
            AIcon { id: arrow; visible: !side.compact && !side.win.isPrivate; name: "chevron-down"; size: 14; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } }
        }
    }
    IconButton { id: fold; visible: !side.compact; anchors { right: parent.right; rightMargin: side.inset; verticalCenter: head.verticalCenter } iconName: "panel-left-close"; tip: qsTr("Slim sidebar"); onClicked: side.win.commands.toggleSidebar() }

    // ---- panels ---------------------------------------------------------------
    AGlass {
        id: picker
        visible: !side.compact
        flat: true
        anchors.top: head.bottom; anchors.topMargin: 9
        x: side.inset; width: parent.width - 2 * x; height: 36; radius: Theme.radius
        readonly property var panels: [{ id: "tabs", icon: "layers", name: qsTr("Tabs") }, { id: "bookmarks", icon: "bookmark", name: qsTr("Bookmarks") },
            { id: "reading", icon: "book-open", name: qsTr("Reading list") }, { id: "history", icon: "history", name: qsTr("History") }, { id: "downloads", icon: "download", name: qsTr("Downloads") }]
        readonly property real cell: (width - 6) / panels.length
        Rectangle {
            x: 3 + picker.cell * picker.panels.findIndex(p => p.id === side.panel); y: 3; width: picker.cell; height: parent.height - 6; radius: Theme.radiusSmall
            color: Theme.dark ? Qt.alpha("#ffffff", 0.11) : "#ffffff"; border.color: Theme.line
            Behavior on x { NumberAnimation { duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce } }
        }
        Row {
            x: 3; y: 3
            Repeater {
                model: picker.panels
                AbstractButton {
                    id: way
                    required property var modelData
                    width: picker.cell; height: picker.height - 6; hoverEnabled: true
                    Accessible.name: modelData.name
                    onClicked: side.panel = modelData.id
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: AFocusRing { target: way }
                    contentItem: Item { AIcon { anchors.centerIn: parent; size: 16; name: way.modelData.icon; color: side.panel === way.modelData.id ? Theme.accentText : way.hovered ? Theme.text : Theme.textFaint } }
                    ATooltip { visible: way.hovered; text: way.modelData.name }
                }
            }
        }
    }

    // ---- tabs -----------------------------------------------------------------
    Item {
        id: tabArea
        visible: !side.onTop && side.panel === "tabs"
        onVisibleChanged: if (visible) tabsArrive.play()
        Enter { id: tabsArrive; item: tabArea; rise: 0; slide: -18 }
        anchors { top: side.compact ? head.bottom : picker.bottom; topMargin: 10; bottom: foot.top; bottomMargin: 6 }
        x: side.inset; width: parent.width - 2 * x
        Flow { // pinned tabs
            id: pins
            width: parent.width; spacing: 6
            readonly property int per: side.compact ? 1 : Math.max(3, Math.min(5, Math.floor((width + spacing) / 58)))
            Repeater {
                model: tabModel
                PinTile { win: side.win; width: (pins.width - (pins.per - 1) * pins.spacing) / pins.per; height: side.compact ? 38 : 44 }
            }
        }
        Item {
            id: add
            anchors { top: pins.bottom; topMargin: pins.height > 0 ? 10 : 0 }
            width: parent.width; height: 36
            AbstractButton {
                id: plus
                width: parent.width - (seek.visible ? 40 : 0); height: parent.height; hoverEnabled: true
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                onClicked: side.win.newTab()
                Accessible.name: qsTr("New tab")
                background: Rectangle { radius: Theme.radius; color: plus.down ? Theme.pressed : plus.hovered ? Theme.hover : "transparent"; Behavior on color { ColorAnimation { duration: Theme.fast } } AFocusRing { target: plus } }
                contentItem: Item {
                    AIcon { x: side.compact ? (parent.width - width) / 2 : 11; anchors.verticalCenter: parent.verticalCenter; name: "plus"; size: 17; color: plus.hovered ? Theme.accentText : Theme.textMuted }
                    AText { visible: !side.compact; x: 39; height: parent.height; text: qsTr("New tab"); color: plus.hovered ? Theme.text : Theme.textMuted }
                    AText { visible: !side.compact && plus.hovered; anchors { right: parent.right; rightMargin: 10 } height: parent.height; text: Shortcuts.sequence("newTab"); font.pixelSize: Theme.tiny; color: Theme.textFaint }
                }
            }
            IconButton { id: seek; visible: !side.compact; anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 34; height: 34; iconSize: 16; iconName: "search"; tip: qsTr("Search the open tabs") + "  " + Shortcuts.sequence("searchTabs"); onClicked: side.win.commands.searchTabs() }
        }
        ListView {
            id: list
            anchors { top: add.bottom; topMargin: 4; bottom: parent.bottom }
            width: parent.width
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            reuseItems: false
            model: WorkspaceTabs { id: tabModel; sourceModel: side.win.tabs; workspace: side.win.tabs.workspace }
            delegate: TabRow { win: side.win; compact: side.compact }
            section.property: "group"
            section.delegate: GroupHead { win: side.win; compact: side.compact }
            currentIndex: { side.win.currentId; return -1; }
            remove: Transition { NumberAnimation { property: "arrived"; to: 0; duration: Theme.normal; easing.type: Theme.ease } }
            property bool jumps: false // see Glide
            function jump() { jumps = true; calm.restart(); }
            Timer { id: calm; interval: 50; onTriggered: list.jumps = false }
            Connections {
                target: list.model
                function onRowsAboutToBeRemoved() { list.jump(); }
                function onRowsAboutToBeMoved() { list.jump(); }
                function onLayoutAboutToBeChanged() { list.jump(); }
            }
            ScrollTo { id: scroll; list: list }
            ScrollBar.vertical: AScrollBar { implicitWidth: 6; padding: 1 }
            Connections {
                target: side.win.tabs
                function onCurrentChanged() {
                    const i = side.win.tabs.idsIn(side.win.tabs.workspace).indexOf(side.win.tabs.current);
                    if (i >= 0) Qt.callLater(() => scroll?.go(i));
                }
            }
        }
    }
    Loader {
        id: panelBox
        active: side.panel !== "tabs" && !side.compact; visible: active
        onLoaded: panelArrive.play()
        Enter { id: panelArrive; item: panelBox; rise: 0; slide: 18 }
        Connections { target: side; function onPanelChanged() { if (side.panel !== "tabs") panelArrive.play(); } }
        anchors { top: picker.bottom; topMargin: 10; bottom: foot.top; bottomMargin: 6 }
        x: side.inset; width: parent.width - 2 * x
        sourceComponent: SidePanel { win: side.win; kind: side.panel; label: picker.panels.find(p => p.id === side.panel)?.name ?? "" }
    }

    // ---- foot --------------------------------------------------------------------
    Column {
        id: foot
        visible: !side.gone
        anchors { bottom: parent.bottom; bottomMargin: 10 }
        x: side.inset; width: parent.width - 2 * x
        spacing: 8
        Flow {
            id: spaces
            visible: !side.win.isPrivate && Workspaces.count > 1 && !(side.compact && side.height < 640) // the badge on top offers them too
            width: parent.width
            spacing: 4
            Repeater {
                model: Workspaces
                AbstractButton {
                    id: dot
                    required property string workspaceId
                    required property string name
                    required property string iconName
                    required property string accent
                    readonly property bool active: workspaceId === side.win.tabs.workspace
                    readonly property int count: side.win.tabs.count, side.win.tabs.countIn(workspaceId)
                    // The active one tells its name; the others stay small.
                    width: side.compact ? spaces.width : active ? Math.min(130, Math.ceil(label.advanceWidth) + 44, Math.max(80, spaces.width - (Workspaces.count - 1) * 36)) : 32; height: 32
                    Behavior on width { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } }
                    TextMetrics { id: label; text: dot.name; font.family: Theme.sans; font.pixelSize: Theme.small; font.weight: Font.Medium }
                    hoverEnabled: true; clip: true
                    Accessible.name: name
                    onClicked: side.win.goToSpace(workspaceId)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    readonly property color ink: Theme.dark ? Qt.tint(accent, "#66ffffff") : Qt.darker(accent, 1.45)
                    background: Rectangle { radius: 16; color: dot.active ? Qt.alpha(dot.accent, 0.20) : dot.hovered ? Theme.hover : "transparent"; border.color: dot.active ? Qt.alpha(dot.accent, 0.45) : "transparent"; AFocusRing { target: dot } }
                    contentItem: Item {
                        AIcon { x: side.compact ? (parent.width - 15) / 2 : 8.5; anchors.verticalCenter: parent.verticalCenter; name: dot.iconName; size: 15; color: dot.active ? dot.ink : dot.hovered ? Theme.text : Theme.textFaint }
                        AText { visible: dot.active && !side.compact; x: 31; height: parent.height; width: parent.width - 40; text: dot.name; font.pixelSize: Theme.small; font.weight: Font.Medium; color: dot.ink }
                        Rectangle { visible: dot.count > 0 && !dot.active; width: 4; height: 4; radius: 2; color: dot.accent; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 2 } }
                    }
                    ATooltip { visible: dot.hovered && !dot.active; text: dot.count ? qsTr("%1, %2 tabs").arg(dot.name).arg(dot.count) : dot.name }
                }
            }
        }
        AGlass {
            width: parent.width; height: dock.height + 8; radius: Theme.radius + 3
            Flow {
                id: dock
                x: 4; y: 4; width: parent.width - 8
                readonly property int fits: Math.max(1, Math.min(Prefs.sidebarItems.length, Math.floor(width / 34)))
                Repeater {
                    model: Prefs.sidebarItems
                    Item {
                        id: nav
                        required property string modelData
                        width: side.compact ? dock.width : Math.floor(dock.width / dock.fits); height: 34
                        IconButton {
                            anchors.centerIn: parent
                            iconName: side.win.icons[nav.modelData] ?? "command"; tip: side.win.labelOf(nav.modelData)
                            active: side.win.isOn(nav.modelData)
                            onClicked: side.win.commands[nav.modelData]?.()
                            Rectangle { // running downloads
                                visible: nav.modelData === "downloads" && Downloads.active > 0
                                height: 3; radius: 2; color: Theme.accent; anchors { bottom: parent.bottom; left: parent.left; margins: 3 }
                                width: (parent.width - 6) * Math.max(0.1, Downloads.progress)
                            }
                        }
                    }
                }
            }
        }
        AbstractButton {
            id: chip
            visible: Prefs.showResourceChip && !side.compact
            width: parent.width; height: 20
            hoverEnabled: true
            onClicked: side.win.openPage("performance")
            Accessible.name: qsTr("Memory use")
            readonly property bool watching: visible && side.win.visible && side.win.active
            property bool held: false
            onWatchingChanged: sync()
            Component.onCompleted: sync()
            Component.onDestruction: if (held) Resources.unwatch(5000)
            function sync() { if (watching === held) return; held = watching; if (held) Resources.watch(5000); else Resources.unwatch(5000); }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            background: null
            contentItem: Item {
                Rectangle { // share of the computer's memory
                    x: 6; width: 46; height: 3; radius: 2; color: Theme.pressed; anchors.verticalCenter: parent.verticalCenter
                    Rectangle { height: 3; radius: 2; color: Theme.accent; width: parent.width * Math.min(1, Resources.memory / Math.max(1, Resources.systemMemory)) }
                }
                AText { x: 60; height: parent.height; font.pixelSize: Theme.tiny; color: chip.hovered ? Theme.text : Theme.textFaint; text: Resources.memory > 0 ? Theme.bytes(Resources.memory) : "…" }
                AText { anchors { right: parent.right; rightMargin: 6 } height: parent.height; font.pixelSize: Theme.tiny; color: chip.hovered ? Theme.text : Theme.textFaint; text: qsTr("CPU %1 %").arg(Resources.cpu.toFixed(1)) }
            }
        }
    }

    Item { // resize
        x: side.win.mirrored ? -3 : side.width - 3; height: parent.height
        width: 6; visible: !side.compact && !side.win.cramped
        HoverHandler { id: edge; cursorShape: Qt.SplitHCursor }
        Rectangle { anchors.centerIn: parent; width: 3; height: 44; radius: 2; color: Theme.accent; opacity: edge.hovered || grip.active ? 0.8 : 0; Behavior on opacity { NumberAnimation { duration: Theme.normal } } }
        DragHandler {
            id: grip
            target: null
            property real from
            onActiveChanged: if (active) from = side.width
            onTranslationChanged: if (active) Prefs.set("sidebarWidth", Math.round(Math.max(224, Math.min(420, from + translation.x * (side.win.mirrored ? -1 : 1)))))
        }
    }
}
