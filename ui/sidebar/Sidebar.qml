// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

Item {
    id: side
    required property var win
    readonly property bool onTop: Prefs.tabLayout === "top" // the tabs are elsewhere: a slim rail stays, or nothing
    readonly property bool compact: Prefs.sidebarCollapsed || onTop
    readonly property bool gone: onTop && Prefs.sidebarCollapsed
    width: gone ? 8 : compact ? 60 : Prefs.sidebarWidth
    Behavior on width { enabled: !grip.active; NumberAnimation { duration: Theme.normal; easing.type: Easing.OutCubic } }

    // ---- workspace ----------------------------------------------------------
    AbstractButton {
        id: head
        visible: !side.gone
        x: 8; y: 8; width: parent.width - 16; height: 38
        hoverEnabled: true
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Accessible.name: qsTr("Workspace: %1").arg(side.win.space.name)
        onClicked: side.win.isPrivate ? undefined : side.win.showSpaceMenu(head)
        background: Rectangle { radius: Theme.radius; color: head.hovered && !side.win.isPrivate ? Theme.hover : "transparent"; AFocusRing { target: head } }
        contentItem: Item {
            Rectangle {
                id: badge
                width: 26; height: 26; radius: 8; x: side.compact ? (parent.width - width) / 2 : 2; anchors.verticalCenter: parent.verticalCenter
                gradient: Gradient { orientation: Gradient.Horizontal; GradientStop { position: 0; color: Theme.accent } GradientStop { position: 1; color: Theme.accentCool } }
                AIcon { anchors.centerIn: parent; size: 14; color: Theme.onAccent; name: side.win.isPrivate ? "venetian-mask" : side.win.space.icon ?? "globe" }
            }
            Column {
                visible: !side.compact
                anchors { left: badge.right; leftMargin: 10; right: arrow.left; verticalCenter: parent.verticalCenter }
                AText { width: parent.width; text: side.win.isPrivate ? qsTr("Private window") : side.win.space.name ?? ""; font.weight: Font.DemiBold }
                AText {
                    width: parent.width; visible: text !== ""; font.pixelSize: Theme.tiny; color: Theme.textFaint
                    text: side.win.isPrivate ? qsTr("Nothing is kept") : side.win.space.ephemeral ? qsTr("Forgotten on exit") : side.win.profileName !== "default" ? qsTr("Profile: %1").arg(side.win.profileName) : ""
                }
            }
            AIcon { id: arrow; visible: !side.compact && !side.win.isPrivate; name: "chevron-down"; size: 14; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } }
        }
    }

    // ---- tabs -----------------------------------------------------------------
    AbstractButton {
        id: add
        visible: !side.onTop
        anchors { top: head.bottom; topMargin: 6 } x: 8; width: parent.width - 16; height: 34
        hoverEnabled: true
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        onClicked: side.win.newTab()
        Accessible.name: qsTr("New tab")
        background: Rectangle { radius: Theme.radius; color: add.down ? Theme.pressed : add.hovered ? Theme.hover : "transparent"; border.color: Theme.line; AFocusRing { target: add } }
        contentItem: Item {
            AIcon { x: side.compact ? (parent.width - width) / 2 : 11; anchors.verticalCenter: parent.verticalCenter; name: "plus"; size: 16 }
            AText { visible: !side.compact; x: 38; height: parent.height; text: qsTr("New tab"); color: Theme.textMuted }
            AText { visible: !side.compact && add.hovered; anchors { right: parent.right; rightMargin: 10 } height: parent.height; text: Shortcuts.sequence("newTab"); font.pixelSize: Theme.tiny; color: Theme.textFaint }
        }
    }
    ListView {
        id: list
        visible: !side.onTop
        anchors { top: add.bottom; topMargin: 8; bottom: foot.top; bottomMargin: 6 }
        x: 8; width: parent.width - 16
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        reuseItems: false
        model: WorkspaceTabs { sourceModel: side.win.tabs; workspace: side.win.tabs.workspace }
        delegate: TabRow { win: side.win; compact: side.compact }
        section.property: "group"
        section.delegate: GroupHead { win: side.win; compact: side.compact }
        currentIndex: { side.win.currentId; return -1; }
        moveDisplaced: Transition { NumberAnimation { property: "y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        displaced: Transition { NumberAnimation { property: "y"; duration: Theme.normal; easing.type: Easing.OutCubic } }
        add: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.normal } }
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 6 }
        Connections {
            target: side.win.tabs
            function onCurrentChanged() {
                const i = side.win.tabs.idsIn(side.win.tabs.workspace).indexOf(side.win.tabs.current);
                if (i >= 0) Qt.callLater(() => list.positionViewAtIndex(i, ListView.Contain));
            }
        }
    }

    // ---- foot --------------------------------------------------------------------
    Column {
        id: foot
        visible: !side.gone
        anchors { bottom: parent.bottom; bottomMargin: 8 }
        x: 8; width: parent.width - 16
        spacing: 6
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Flow {
            id: spaces
            visible: !side.win.isPrivate
            width: parent.width
            spacing: side.compact ? 4 : Math.max(2, Math.min(10, (width - 32 * Workspaces.count) / Math.max(1, Workspaces.count - 1)))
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
                    width: side.compact ? spaces.width : 32; height: 32
                    hoverEnabled: true
                    Accessible.name: name
                    onClicked: side.win.goToSpace(workspaceId)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    background: Rectangle { radius: 9; color: dot.active ? Qt.alpha(dot.accent, 0.22) : dot.hovered ? Theme.hover : "transparent"; border.color: dot.active ? Qt.alpha(dot.accent, 0.6) : "transparent"; AFocusRing { target: dot } }
                    contentItem: Item {
                        AIcon { anchors.centerIn: parent; name: dot.iconName; size: 15; color: dot.active ? (Theme.dark ? Qt.tint(dot.accent, "#66ffffff") : Qt.darker(dot.accent, 1.45)) : Theme.textMuted }
                        Rectangle { visible: dot.count > 0 && !dot.active; width: 5; height: 5; radius: 3; color: dot.accent; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: -3 } }
                    }
                    ATooltip { visible: dot.hovered; text: dot.count ? qsTr("%1, %2 tabs").arg(dot.name).arg(dot.count) : dot.name }
                }
            }
        }
        Flow {
            width: parent.width
            readonly property int fits: Math.max(2, Math.min(Prefs.sidebarItems.length, Math.floor((width + 2) / 34)))
            spacing: side.compact ? 4 : Math.min(12, (width - 32 * fits) / (fits - 1))
            Repeater {
                model: Prefs.sidebarItems
                IconButton {
                    id: nav
                    required property string modelData
                    width: side.compact ? parent.width : 32
                    iconName: side.win.icons[modelData] ?? "command"; tip: side.win.labelOf(modelData)
                    active: side.win.isOn(modelData)
                    onClicked: side.win.commands[modelData]?.()
                    Rectangle { // running downloads
                        visible: nav.modelData === "downloads" && Downloads.active > 0
                        height: 3; radius: 2; color: Theme.accent; anchors { bottom: parent.bottom; left: parent.left; margins: 3 }
                        width: (parent.width - 6) * Math.max(0.1, Downloads.progress)
                    }
                }
            }
        }
        AbstractButton {
            id: chip
            visible: Prefs.showResourceChip && !side.compact
            width: parent.width; height: 26
            hoverEnabled: true
            onClicked: side.win.openPage("performance")
            Accessible.name: qsTr("Memory use")
            readonly property bool watching: visible && side.win.visible && side.win.active
            property bool held: false
            onWatchingChanged: sync()
            Component.onCompleted: sync()
            Component.onDestruction: if (held) Resources.unwatch(5000)
            function sync() { if (watching === held) return; held = watching; if (held) Resources.watch(5000); else Resources.unwatch(5000); }
            background: Rectangle { radius: Theme.radiusSmall; color: chip.hovered ? Theme.hover : "transparent" }
            contentItem: Item {
                AIcon { x: 8; name: "memory-stick"; size: 13; color: Theme.textFaint; anchors.verticalCenter: parent.verticalCenter }
                AText { x: 28; height: parent.height; font.pixelSize: Theme.tiny; color: Theme.textFaint; text: Resources.memory > 0 ? Theme.bytes(Resources.memory) : "…" }
                AText { anchors { right: parent.right; rightMargin: 8 } height: parent.height; font.pixelSize: Theme.tiny; color: Theme.textFaint; text: qsTr("CPU %1 %").arg(Resources.cpu.toFixed(1)) }
            }
        }
    }

    Item { // resize
        anchors { right: parent.right; rightMargin: -3; top: parent.top; bottom: parent.bottom }
        width: 6; visible: !side.compact
        HoverHandler { cursorShape: Qt.SplitHCursor }
        DragHandler {
            id: grip
            target: null
            property real from
            onActiveChanged: if (active) from = side.width
            onTranslationChanged: if (active) Prefs.set("sidebarWidth", Math.round(Math.max(210, Math.min(420, from + translation.x))))
        }
    }
}
