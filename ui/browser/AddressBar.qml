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
        const target = Address.resolve(text, win.searchEngine);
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
        // Commands the browser knows by name, such as “clear” or “downloads”.
        if (text.length > 2) for (const c of Shortcuts.list().filter(c => c.label.toLowerCase().includes(text.toLowerCase())).slice(0, 1)) found.push({ kind: "command", title: c.label, url: text, action: c.action, keys: c.keys });
        for (const s of Library.suggest(text, win.tabs.workspace, 5)) if (!found.some(f => f.url === s.url)) found.push(s);
        for (const r of Library.reading()) if (found.length < 8 && (r.title + r.url).toLowerCase().includes(text.toLowerCase()) && !found.some(f => f.url === r.url)) found.push({ kind: "reading", title: r.title, url: r.url });
        known = found.slice(0, 7);
        merge();
        suggestions.open();
        Suggestions.ask(text, win.isPrivate);
    }
    property var known: []
    // Ideas of the search engine come later and go below what is known here.
    function merge() { hits = known.concat(Suggestions.list.filter(s => s.toLowerCase() !== input.text.trim().toLowerCase()).slice(0, 4).map(s => ({ kind: "suggest", title: s, url: s }))); }
    Connections { target: Suggestions; enabled: suggestions.opened; function onChanged() { if (bar.at < 0) bar.merge(); } }
    function searchWith(engine) {
        const text = input.text.trim();
        suggestions.close();
        if (text) win.go(Address.searchUrl(text, engine));
        win.focusPage();
    }
    function choose(hit, background) {
        if (hit.kind === "tab") { suggestions.close(); win.tabs.setCurrent(hit.tabId); win.focusPage(); }
        else if (hit.kind === "command") { suggestions.close(); input.text = address; win.commands[hit.action](); }
        else if (hit.kind === "suggest") { suggestions.close(); if (background) win.openTab(Address.searchUrl(hit.title, win.searchEngine), true); else win.go(Address.searchUrl(hit.title, win.searchEngine)); }
        else go(hit.kind === "search" ? input.text : hit.url, background);
    }

    implicitHeight: Theme.control + 4
    radius: Theme.radius + 1
    color: editing ? Theme.raised : hover.hovered ? Theme.pressed : Theme.field
    border.color: editing ? Theme.accentLine : hover.hovered ? Theme.lineStrong : Theme.line
    Behavior on border.color { ColorAnimation { duration: Theme.fast } }
    Rectangle { // a halo while typing
        anchors { fill: parent; margins: -3 } radius: parent.radius + 3; color: "transparent"; border { width: 3; color: Theme.accentSoft }
        opacity: bar.editing ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Theme.normal } }
    }
    Behavior on color { ColorAnimation { duration: Theme.fast } }
    HoverHandler { id: hover }

    // Progress along the lower edge
    Rectangle {
        id: line
        readonly property bool busy: bar.tab?.loading ?? false
        readonly property real want: busy ? Math.max(8, bar.tab?.progress ?? 0) : 100
        property real at: 100
        property bool ahead: false
        onWantChanged: { ahead = want > at; at = want; } // it never runs backwards
        Behavior on at { enabled: line.ahead; NumberAnimation { duration: Theme.slow; easing.type: Easing.OutCubic } }
        opacity: busy ? 1 : 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: line.busy ? Theme.fast : Theme.slow } }
        anchors { bottom: parent.bottom; left: parent.left; leftMargin: 14 }
        height: 2; radius: 1
        gradient: Gradient { orientation: Gradient.Horizontal; GradientStop { position: 0; color: Qt.alpha(Theme.accent, 0.15) } GradientStop { position: 1; color: Theme.accentText } }
        width: (parent.width - 28) * at / 100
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
    IconButton {
        visible: !lock.visible
        x: 4; anchors.verticalCenter: parent.verticalCenter
        width: 28; height: 28; iconSize: 15
        iconName: "search"; tip: qsTr("Search or enter an address")
        onClicked: bar.edit()
    }

    TextField {
        id: input
        anchors { left: parent.left; leftMargin: 34; right: tail.left; top: parent.top; bottom: parent.bottom }
        background: null
        leftPadding: 2; rightPadding: 6
        verticalAlignment: TextInput.AlignVCenter
        font.family: Theme.sans; font.pixelSize: Theme.body
        color: activeFocus ? Theme.text : "transparent"
        selectionColor: Theme.accent; selectedTextColor: Theme.accentInk
        selectByMouse: true
        placeholderText: activeFocus || !bar.address ? qsTr("Search with %1 or enter an address").arg(Address.engineName) : ""
        placeholderTextColor: Theme.textFaint
        inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
        Accessible.name: qsTr("Address and search bar")
        onActiveFocusChanged: if (activeFocus) selectAll(); else { text = bar.address; suggestions.close(); Suggestions.clear(); }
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
        IconButton { // what this site has been allowed to use
            readonly property var given: bar.web ? (Permissions.revision, Permissions.forSite(bar.tab.profile, bar.tab.url).filter(p => p.state === "allow")) : []
            visible: given.length > 0; width: 28; height: 28; iconSize: 15
            iconName: given.length ? bar.win.permissionIcon(given[0].kind) : ""
            tip: qsTr("This site may: %1").arg(given.map(p => Permissions.label(p.kind)).join(", ")); onClicked: bar.win.toggleSitePanel()
        }
        IconButton { id: keyButton; visible: (bar.tab?.logins.length ?? 0) > 0; width: 28; height: 28; iconSize: 15; iconName: "key-round"; active: true; tip: qsTr("Fill in a saved login"); onClicked: bar.win.showLogins(keyButton) }
        IconButton {
            objectName: "addressBookmark"
            readonly property bool saved: Library.bookmarksRevision, bar.web && Library.isBookmarked(bar.tab.url, bar.win.tabs.workspace)
            width: 28; height: 28; iconSize: 15
            visible: bar.web && !bar.win.onTop // there it has a place of its own
            iconName: saved ? "bookmark-check" : "bookmark"; active: saved
            tip: saved ? qsTr("Remove the bookmark") : qsTr("Bookmark this page")
            onClicked: bar.win.toggleBookmark()
        }
        AbstractButton {
            id: shieldButton
            objectName: "addressShield"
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
        transformOrigin: Popup.Top
        y: bar.height + 8; padding: 8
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
                    width: suggestions.availableWidth; height: 40
                    radius: Theme.radius
                    color: bar.at === index ? Theme.accentSoft : area.containsMouse ? Theme.hover : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.fast } }
                    readonly property bool site: ["go", "tab", "bookmark", "history", "reading"].includes(modelData.kind)
                    SiteBadge { visible: hit.site; x: 11; size: 17; anchors.verticalCenter: parent.verticalCenter; host: Theme.bareHost(hit.modelData.kind === "go" ? "https://" + String(hit.modelData.url).replace(/^[a-z]+:\/+/, "") : hit.modelData.url) }
                    AIcon { visible: !hit.site; x: 12; anchors.verticalCenter: parent.verticalCenter; size: 15; color: bar.at === hit.index ? Theme.accentText : Theme.textMuted; name: hit.modelData.kind === "command" ? bar.win.icons[hit.modelData.action] ?? "command" : "search" }
                    AIcon { // which list it comes from
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } size: 13; color: Theme.textFaint
                        name: ({ tab: "layers", bookmark: "bookmark", history: "clock", reading: "book-open", command: "command" })[hit.modelData.kind] ?? ""
                    }
                    AText { id: name; x: 40; height: parent.height; width: Math.min(implicitWidth, parent.width * 0.55); text: hit.modelData.title || hit.modelData.url }
                    AText {
                        anchors { left: name.right; leftMargin: 10; right: parent.right; rightMargin: 34 } height: parent.height
                        color: Theme.textFaint; font.pixelSize: Theme.small
                        text: hit.modelData.kind === "search" ? qsTr("Search with %1").arg(Address.engineName) : hit.modelData.kind === "go" ? qsTr("Open this address")
                            : hit.modelData.kind === "command" ? hit.modelData.keys : hit.modelData.kind === "suggest" ? "" : hit.modelData.kind === "tab" ? qsTr("Switch to the open tab") : hit.modelData.title ? hit.modelData.url : ""
                    }
                    MouseArea {
                        id: area
                        anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                        onClicked: mouse => { bar.choose(hit.modelData, mouse.button === Qt.MiddleButton); if (hit.modelData.kind !== "command") bar.win.focusPage(); }
                    }
                }
            }
            Rectangle { width: parent.width; height: 1; color: Theme.line; opacity: 0.8 }
            Item { // the same words, another engine
                width: parent.width; height: engines.implicitHeight + 16
                AText { id: lead; x: 12; y: 9; height: 28; text: qsTr("Search with"); font.pixelSize: Theme.small; color: Theme.textFaint }
                Flow {
                    id: engines
                    x: lead.width + 22; y: 9; spacing: 4; width: Math.max(1, parent.width - x)
                    Repeater {
                        model: Address.engines
                        AbstractButton {
                            id: engine
                            required property var modelData
                            readonly property bool own: modelData.name === Address.engineName
                            objectName: "searchEngine-" + modelData.id
                            width: Math.min(engines.width, word.implicitWidth + 20); height: 28; hoverEnabled: true
                            focusPolicy: Qt.NoFocus
                            Accessible.name: qsTr("Search with %1").arg(modelData.name)
                            onClicked: bar.searchWith(modelData.id)
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            background: Rectangle { radius: 14; color: engine.hovered ? Theme.pressed : engine.own ? Theme.accentSoft : "transparent" }
                            contentItem: Item { AText { id: word; anchors.centerIn: parent; width: Math.max(0, engine.width - 20); text: engine.modelData.name; font.pixelSize: Theme.small; color: engine.own ? Theme.accentText : Theme.textMuted } }
                            ATooltip { visible: engine.hovered; text: qsTr("Or type !%1 before the words").arg(engine.modelData.keyword) }
                        }
                    }
                }
            }
        }
    }
}
