// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

Rectangle {
    id: bar
    required property var win
    readonly property var tab: win.currentTab
    readonly property bool editing: input.activeFocus
    readonly property string address: tab ? Address.display(tab.url) : ""
    readonly property bool web: !!tab && !tab.internal
    readonly property bool secure: String(tab?.url).startsWith("https:")
    readonly property string level: Shield.revision, SiteRules.revision, web ? Shield.levelFor(tab.url) : "off"
    property var hits: []
    property int at: -1

    function edit() { input.forceActiveFocus(); input.selectAll(); }
    function go(text, background) {
        const target = Address.resolve(text);
        suggestions.close();
        if (String(target) === "") return;
        if (background) win.openTab(target, true);
        else win.go(target);
    }
    function lookUp() {
        const text = input.text.trim();
        at = -1;
        if (!text || !editing) { hits = []; suggestions.close(); return; }
        const found = [{ kind: String(Address.asAddress(text)) ? "go" : "search", title: text, url: text }];
        for (const t of win.tabs.search(text)) found.push(t);
        for (const s of Library.suggest(text, win.tabs.workspace, 6)) if (!found.some(f => f.url === s.url)) found.push(s);
        hits = found.slice(0, 8);
        suggestions.open();
    }
    function choose(hit, background) {
        if (hit.kind === "tab") { suggestions.close(); win.tabs.setCurrent(hit.tabId); win.focusPage(); }
        else go(hit.kind === "search" ? input.text : hit.url, background);
    }

    implicitHeight: 36
    radius: 12
    color: editing ? Theme.raised : hover.hovered ? Theme.pressed : Theme.field
    border.color: editing ? Theme.accentLine : Theme.line
    Behavior on color { ColorAnimation { duration: Theme.fast } }
    HoverHandler { id: hover }

    // Progress along the lower edge
    Rectangle {
        visible: bar.tab?.loading ?? false
        anchors { bottom: parent.bottom; left: parent.left; leftMargin: 12 }
        height: 2; radius: 1; color: Theme.accent
        width: (parent.width - 24) * Math.max(8, bar.tab?.progress ?? 0) / 100
        Behavior on width { NumberAnimation { duration: Theme.normal } }
    }

    IconButton {
        id: lock
        x: 4; anchors.verticalCenter: parent.verticalCenter
        width: 28; height: 28; iconSize: 15
        visible: bar.web
        iconName: bar.secure ? "lock" : "lock-open"
        iconColor: bar.secure ? Theme.textMuted : Theme.warning
        tip: bar.secure ? qsTr("Encrypted connection. Site settings") : qsTr("Not encrypted. Site settings")
        onClicked: bar.win.toggleSitePanel()
    }
    AIcon { visible: !lock.visible; name: "search"; size: 15; x: 12; anchors.verticalCenter: parent.verticalCenter; color: Theme.textFaint }

    TextField {
        id: input
        anchors { left: parent.left; leftMargin: 34; right: tail.left; top: parent.top; bottom: parent.bottom }
        background: null
        leftPadding: 2; rightPadding: 6
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.sans; font.pixelSize: Theme.body
        color: activeFocus ? Theme.text : "transparent"
        selectionColor: Theme.accent; selectedTextColor: Theme.onAccent
        selectByMouse: true
        placeholderText: activeFocus || !bar.address ? qsTr("Search with %1 or enter an address").arg(Address.engineName) : ""
        placeholderTextColor: Theme.textFaint
        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
        Accessible.name: qsTr("Address and search bar")
        onActiveFocusChanged: if (activeFocus) selectAll(); else { text = bar.address; suggestions.close(); }
        onTextEdited: bar.lookUp()
        onAccepted: {}
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                if (bar.hits.length) {
                    bar.at = (bar.at + (event.key === Qt.Key_Down ? 1 : bar.at < 0 ? 0 : -1) + bar.hits.length) % bar.hits.length;
                    text = bar.hits[bar.at].url;
                }
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                const background = event.modifiers & Qt.AltModifier;
                if (bar.at >= 0) bar.choose(bar.hits[bar.at], background); else bar.go(text, background);
                if (!background) bar.win.focusPage();
            } else if (event.key === Qt.Key_Escape) {
                text = bar.address; suggestions.close(); bar.win.focusPage();
            } else return;
            event.accepted = true;
        }
        Connections { target: bar; function onAddressChanged() { if (!input.activeFocus) input.text = bar.address; } }
        Component.onCompleted: text = bar.address

        // While reading, the host stands out and the rest steps back.
        Row {
            anchors { fill: parent; leftMargin: 2 }
            visible: !input.activeFocus
            clip: true
            readonly property var parts: bar.address.match(/^(?:https?:\/\/(?:www\.)?)?([^/?#]*)(.*)$/) ?? ["", bar.address, ""]
            readonly property bool plain: !/^https?:/.test(bar.address)
            AText { text: parent.plain ? bar.address : parent.parts[1]; height: parent.height; elide: Text.ElideNone }
            AText { text: parent.plain || parent.parts[2] === "/" ? "" : parent.parts[2]; height: parent.height; color: Theme.textFaint; elide: Text.ElideNone }
        }
        HoverHandler { cursorShape: Qt.IBeamCursor }
        // First click selects everything, a second one places the cursor.
        MouseArea { anchors.fill: parent; enabled: !input.activeFocus; cursorShape: Qt.IBeamCursor; onPressed: bar.edit() }
    }

    Row {
        id: tail
        anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
        IconButton { id: keyButton; visible: (bar.tab?.logins.length ?? 0) > 0; width: 28; height: 28; iconSize: 15; iconName: "key-round"; active: true; tip: qsTr("Fill in a saved login"); onClicked: bar.win.showLogins(keyButton) }
        IconButton {
            readonly property bool saved: Library.bookmarksRevision, bar.web && Library.isBookmarked(bar.tab.url, bar.win.tabs.workspace)
            width: 28; height: 28; iconSize: 15
            visible: bar.web
            iconName: saved ? "bookmark-check" : "bookmark"; active: saved
            tip: saved ? qsTr("Remove the bookmark") : qsTr("Bookmark this page")
            onClicked: bar.win.toggleBookmark()
        }
        AbstractButton {
            id: shieldButton
            readonly property int blocked: Shield.revision, bar.web ? Shield.blockedOn(bar.tab.url, bar.tab.ephemeral) : 0
            visible: bar.web
            width: count.visible ? count.implicitWidth + 40 : 30; height: 28
            hoverEnabled: true
            Accessible.name: qsTr("AETHER Shield: %1 blocked").arg(blocked)
            onClicked: bar.win.toggleSitePanel()
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            background: Rectangle { radius: 9; color: bar.level === "off" ? "transparent" : shieldButton.hovered ? Qt.alpha(Theme.accent, 0.28) : Theme.accentSoft; AFocusRing { target: shieldButton } }
            contentItem: Item {
                AIcon { x: 0; anchors.verticalCenter: parent.verticalCenter; size: 15; name: bar.level === "off" ? "shield-off" : "shield"; color: bar.level === "off" ? Theme.warning : Theme.accentText }
                AText { id: count; x: 22; height: parent.height; visible: shieldButton.blocked > 0 && bar.level !== "off"; text: shieldButton.blocked; font.pixelSize: Theme.small; font.weight: Font.DemiBold; color: Theme.accentText; elide: Text.ElideNone }
            }
            leftPadding: 8
            ATooltip { visible: shieldButton.hovered; text: bar.level === "off" ? qsTr("Shield is off for this site") : qsTr("AETHER Shield: %1 requests blocked on this page").arg(shieldButton.blocked) }
        }
    }

    APopup {
        id: suggestions
        y: bar.height + 6
        width: bar.width
        focus: false
        closePolicy: Popup.CloseOnPressOutsideParent
        contentItem: Column {
            Repeater {
                model: bar.hits
                Rectangle {
                    id: hit
                    required property var modelData
                    required property int index
                    width: suggestions.availableWidth; height: 36
                    radius: Theme.radiusSmall
                    color: bar.at === index ? Theme.accentSoft : area.containsMouse ? Theme.hover : "transparent"
                    AIcon {
                        x: 10; anchors.verticalCenter: parent.verticalCenter; size: 15
                        name: ({ go: "globe", search: "search", tab: "layers", bookmark: "bookmark", history: "clock" })[hit.modelData.kind]
                    }
                    AText { id: name; x: 36; height: parent.height; width: Math.min(implicitWidth, parent.width * 0.55); text: hit.modelData.title || hit.modelData.url }
                    AText {
                        anchors { left: name.right; leftMargin: 10; right: parent.right; rightMargin: 10 } height: parent.height
                        color: Theme.textFaint; font.pixelSize: Theme.small
                        text: hit.modelData.kind === "search" ? qsTr("Search with %1").arg(Address.engineName) : hit.modelData.kind === "go" ? qsTr("Open this address")
                            : hit.modelData.kind === "tab" ? qsTr("Switch to the open tab") : hit.modelData.title ? hit.modelData.url : ""
                    }
                    MouseArea {
                        id: area
                        anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                        onClicked: mouse => { bar.choose(hit.modelData, mouse.button === Qt.MiddleButton); bar.win.focusPage(); }
                    }
                }
            }
        }
    }
}
