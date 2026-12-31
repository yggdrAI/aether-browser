// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// Everything about the current site: protection, scripts, requests, access.
APopup {
    id: panel
    focus: true
    required property var win
    readonly property var tab: win.currentTab
    readonly property url url: tab && !tab.internal ? tab.url : ""
    readonly property string site: Shield.siteOf(url)
    readonly property bool isPrivate: tab?.ephemeral ?? false
    readonly property var report: opened ? (Shield.revision, SiteRules.revision, Shield.report(url, isPrivate)) : ({ domains: [] })
    readonly property var granted: opened && tab ? (Permissions.revision, Permissions.forSite(tab.profile, url)) : []
    property bool temporary: true
    property bool touched: false
    property string openHost
    transformOrigin: Popup.TopRight
    property bool files: false           // single scripts instead of hosts
    readonly property var scripts: opened && files ? (Shield.revision, Shield.scriptsOn(url, isPrivate)) : []
    function fileRule(s) { return "||" + s.url.replace(/^[a-z]+:\/\//, "") + "^$script,domain=" + site; }
    readonly property var categories: ["script", "xhr", "frame", "image", "style", "font", "media", "other"]
    readonly property var categoryNames: ({ script: qsTr("Scripts"), xhr: qsTr("Data"), frame: qsTr("Frames"), image: qsTr("Images"), style: qsTr("Styles"), font: qsTr("Fonts"), media: qsTr("Media"), other: qsTr("Other"), popup: qsTr("Pop-ups"), redirect: qsTr("Redirects") })

    function rule(target, category, action) {
        if (action === "") SiteRules.remove(site, target, category);
        else SiteRules.set(site, target, category, action, temporary || isPrivate);
        touched = true;
    }
    function reload() { touched = false; close(); win.reload(); }
    onOpened: { temporary = true; touched = false; openHost = ""; }

    width: 404
    padding: 16
    contentItem: Column {
        spacing: Theme.gap3
        Row {
            width: parent.width; spacing: 10
            SiteBadge { size: 26; icon: panel.tab?.view?.icon ?? ""; host: panel.site; anchors.verticalCenter: parent.verticalCenter }
            Column {
                width: parent.width - 80
                AText { width: parent.width; text: panel.site || qsTr("Local file"); font.weight: Font.DemiBold; font.pixelSize: 15 }
                AText {
                    width: parent.width; font.pixelSize: Theme.small
                    readonly property bool secure: String(panel.url).startsWith("https:")
                    text: secure ? qsTr("The connection is encrypted") : qsTr("The connection is not encrypted"); color: secure ? Theme.textMuted : Theme.warning
                }
            }
            IconButton { iconName: "ellipsis"; tip: qsTr("More"); id: more; onClicked: moreMenu.show([
                { text: qsTr("Reset everything for this site"), icon: "undo-2", run: () => { SiteRules.resetSite(panel.site); Permissions.forgetSite(panel.url); panel.touched = true; } },
                { text: qsTr("Delete this site's cookies"), icon: "cookie", run: () => { Profiles.clearSiteCookies(panel.tab.profile, panel.site); panel.touched = true; } },
                null,
                { text: qsTr("Shield dashboard"), icon: "shield", run: () => { panel.close(); panel.win.openPage("shield"); } }], -200, 34) 
                AMenu { id: moreMenu }
            }
        }
        Rectangle {
            width: parent.width; height: 64; radius: Theme.radius + 2
            color: panel.report.level === "off" ? Theme.field : Theme.accentSoft
            border.color: panel.report.level === "off" ? Theme.line : Theme.accentLine
            AIcon { id: sh; x: 14; anchors.verticalCenter: parent.verticalCenter; size: 24; name: panel.report.level === "off" ? "shield-off" : "shield-check"; color: panel.report.level === "off" ? Theme.warning : Theme.accentText }
            Column {
                anchors { left: sh.right; leftMargin: 12; right: relax.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                spacing: 2
                AText { width: parent.width; font.weight: Font.DemiBold; text: panel.report.level === "off" ? qsTr("Shield is off here") : qsTr("%1 blocked on this page").arg(Theme.number(panel.report.blocked)) }
                AText { width: parent.width; font.pixelSize: Theme.tiny; color: Theme.textMuted; text: panel.report.level === "off" ? qsTr("Nothing is filtered") : qsTr("Ads %1 · Trackers %2 · Scripts %3").arg((panel.report.ads ?? 0) + (panel.report.popups ?? 0)).arg((panel.report.trackers ?? 0) + (panel.report.social ?? 0)).arg(panel.report.scripts ?? 0) }
            }
            AButton {
                id: relax
                anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                height: 30
                text: panel.report.level === "off" ? qsTr("Turn on") : qsTr("Fix site")
                iconName: panel.report.level === "off" ? "" : "wrench"
                // For a site that does not work, until the browser closes: first only what tends to break pages, then everything.
                onClicked: {
                    if (panel.report.level === "off") SiteRules.set(panel.site, "*", "shield", Prefs.shieldLevel === "off" ? "standard" : Prefs.shieldLevel, panel.isPrivate);
                    else SiteRules.set(panel.site, "*", "shield", panel.report.level === "gentle" ? "off" : "gentle", true);
                    panel.reload();
                }
                ATooltip { visible: relax.hovered && panel.report.level !== "off"; text: panel.report.level === "gentle" ? qsTr("Still not working? This turns the Shield off here until you close AETHER.") : qsTr("Site not working? This stops filtering ads and changing the page, but still blocks trackers. Until you close AETHER.") }
            }
        }
        ASegments {
            width: parent.width
            options: [{ value: "off", label: qsTr("Off") }, { value: "gentle", label: qsTr("Gentle") }, { value: "standard", label: qsTr("Standard") }, { value: "strict", label: qsTr("Strict") }]
            value: panel.report.level
            onPicked: v => panel.rule("*", "shield", v)
        }
        Item {
            width: parent.width; height: 30
            AText { height: parent.height; text: qsTr("JavaScript on this site") }
            ASwitch { anchors { right: parent.right; verticalCenter: parent.verticalCenter } Accessible.name: qsTr("JavaScript"); on: SiteRules.revision, Shield.javaScriptAllowed(panel.url); onFlipped: v => panel.rule("*", "javascript", v ? "allow" : "block") }
        }
        Item {
            width: parent.width; height: 34
            AText { height: parent.height; text: qsTr("Cookies") }
            AText { x: 60; height: parent.height; font.pixelSize: Theme.tiny; color: Theme.textFaint; text: panel.opened && panel.tab ? qsTr("%1 stored").arg(Profiles.siteCookieCount(panel.tab.profile, panel.site)) : "" }
            ASelect {
                anchors.right: parent.right; width: 190
                options: [{ value: "", label: Prefs.blockThirdPartyCookies ? qsTr("Only from this site") : qsTr("All") }, { value: "allow", label: qsTr("All, also third-party") }, { value: "block", label: qsTr("None") }]
                value: SiteRules.revision, SiteRules.exact(panel.site, "*", "cookies")
                onPicked: v => panel.rule("*", "cookies", v)
            }
        }
        AButton { width: parent.width; iconName: "eraser"; text: qsTr("Remove something from the page"); onClicked: { panel.close(); panel.tab.pick(); } }
        Rectangle { width: parent.width; height: 1; color: Theme.line }
        Item {
            width: parent.width; height: 26
            Row { spacing: 14; height: parent.height
                Repeater { model: [[false, qsTr("Connections")], [true, qsTr("Scripts")]]
                    AText { id: kind; required property var modelData; height: parent.height; text: modelData[1]; font.weight: panel.files === modelData[0] ? Font.DemiBold : Font.Normal; color: panel.files === modelData[0] ? Theme.text : Theme.textFaint; TapHandler { onTapped: panel.files = kind.modelData[0] } HoverHandler { cursorShape: Qt.PointingHandCursor } } }
                AText { height: parent.height; text: panel.files ? panel.scripts.length : panel.report.domains.length; color: Theme.textFaint }
            }
            Row {
                anchors.right: parent.right; spacing: 8; height: parent.height
                visible: !panel.isPrivate && !panel.files
                AText { height: parent.height; text: qsTr("Remember changes"); font.pixelSize: Theme.small; color: Theme.textMuted }
                ASwitch { on: !panel.temporary; onFlipped: v => panel.temporary = !v; anchors.verticalCenter: parent.verticalCenter; Accessible.name: qsTr("Remember changes") }
            }
        }
        ListView { // one script at a time; these rules stay until they are undone
            visible: panel.files
            width: parent.width; height: Math.min(contentHeight, 260); clip: true; boundsBehavior: Flickable.StopAtBounds
            model: panel.scripts
            ScrollBar.vertical: ScrollBar { width: 6 }
            delegate: Item {
                id: file
                required property var modelData
                readonly property bool mine: FilterLists.customRules.split("\n").includes(panel.fileRule(modelData))
                width: ListView.view.width - 8; height: 40
                AText { x: 6; y: 3; width: parent.width - 50; text: file.modelData.name || "/"; font.pixelSize: Theme.small; elide: Text.ElideLeft; color: file.modelData.blocked || file.mine ? Theme.textFaint : Theme.text; font.strikeout: file.modelData.blocked || file.mine }
                AText { x: 6; y: 20; width: parent.width - 50; text: file.modelData.host + (file.mine ? qsTr(" · blocked by you") : file.modelData.blocked ? qsTr(" · blocked") : ""); font.pixelSize: Theme.tiny; color: Theme.textFaint }
                IconButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } visible: !panel.isPrivate && (file.mine || !file.modelData.blocked); width: 28; height: 28; iconSize: 14; iconName: file.mine ? "undo-2" : "ban"; active: file.mine; tip: file.mine ? qsTr("Allow this script again") : qsTr("Block this script here")
                    onClicked: { if (file.mine) FilterLists.removeCustomRule(panel.fileRule(file.modelData)); else FilterLists.addCustomRule(panel.fileRule(file.modelData)); panel.touched = true; } }
            }
        }
        ListView {
            id: hosts
            visible: !panel.files
            width: parent.width
            height: Math.min(contentHeight, 260)
            clip: true
            model: panel.report.domains
            boundsBehavior: Flickable.StopAtBounds
            // Counts change while a page loads; the list must not jump back.
            property real keep: 0
            onModelChanged: contentY = Math.min(keep, Math.max(0, contentHeight - height))
            onContentYChanged: if (moving) keep = contentY
            ScrollBar.vertical: ScrollBar { width: 6 }
            delegate: Column {
                id: host
                required property var modelData
                readonly property bool open: panel.openHost === modelData.host
                readonly property string own: SiteRules.revision, SiteRules.exact(panel.site, modelData.host, "*")
                width: hosts.width - 8
                Rectangle {
                    width: parent.width; height: 32; radius: Theme.radiusSmall
                    color: hostHover.hovered ? Theme.hover : "transparent"
                    HoverHandler { id: hostHover }
                    TapHandler { onTapped: panel.openHost = host.open ? "" : host.modelData.host }
                    AIcon { x: 6; name: host.open ? "chevron-down" : "chevron-right"; size: 13; anchors.verticalCenter: parent.verticalCenter }
                    AText { x: 26; width: parent.width - 190; height: parent.height; text: host.modelData.host; font.pixelSize: Theme.small; elide: Text.ElideLeft; color: host.modelData.thirdParty ? Theme.text : Theme.textMuted }
                    AText {
                        anchors { right: choice.left; rightMargin: 8 } height: parent.height; font.pixelSize: Theme.tiny
                        color: host.modelData.blocked ? Theme.accentText : Theme.textFaint
                        text: host.modelData.blocked ? qsTr("%1 blocked").arg(host.modelData.blocked) : host.modelData.allowed
                    }
                    Row {
                        id: choice
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        IconButton { width: 26; height: 26; iconSize: 14; iconName: "check"; active: host.own === "allow"; tip: host.own === "allow" ? qsTr("Allowed. Click to undo") : qsTr("Allow everything from here"); onClicked: panel.rule(host.modelData.host, "*", host.own === "allow" ? "" : "allow") }
                        IconButton { width: 26; height: 26; iconSize: 14; iconName: "ban"; active: host.own === "block"; iconColor: host.own === "block" ? Theme.bad : hovered ? Theme.text : Theme.textMuted; tip: host.own === "block" ? qsTr("Blocked. Click to undo") : qsTr("Block everything from here"); onClicked: panel.rule(host.modelData.host, "*", host.own === "block" ? "" : "block") }
                    }
                }
                Flow {
                    visible: host.open
                    x: 26; width: parent.width - 30; spacing: 5; bottomPadding: 8; topPadding: 2
                    Repeater {
                        model: host.open ? panel.categories.filter(c => host.modelData.categories[c] || SiteRules.exact(panel.site, host.modelData.host, c)) : []
                        AbstractButton {
                            id: cat
                            required property string modelData
                            readonly property string own: SiteRules.revision, SiteRules.exact(panel.site, host.modelData.host, modelData)
                            readonly property var n: host.modelData.categories[modelData] ?? { allowed: 0, blocked: 0 }
                            width: catText.implicitWidth + 18; height: 25
                            hoverEnabled: true
                            // default -> block -> allow -> default
                            onClicked: panel.rule(host.modelData.host, modelData, own === "" ? "block" : own === "block" ? "allow" : "")
                            background: Rectangle { radius: 7; color: cat.hovered ? Theme.pressed : Theme.field; border.color: cat.own === "block" ? Theme.bad : cat.own === "allow" ? Theme.good : Theme.line }
                            contentItem: AText { id: catText; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideNone; font.pixelSize: Theme.tiny; color: cat.own ? Theme.text : Theme.textMuted
                                text: panel.categoryNames[cat.modelData] + " " + (cat.n.allowed + cat.n.blocked) + (cat.own === "block" ? qsTr(" · blocked") : cat.own === "allow" ? qsTr(" · allowed") : cat.n.blocked ? qsTr(" (%1 stopped)").arg(cat.n.blocked) : "") }
                            ATooltip { visible: cat.hovered; text: qsTr("Click to change: block, allow, automatic") }
                        }
                    }
                }
            }
        }
        AText { visible: panel.files ? !panel.scripts.length : !panel.report.domains.length; text: qsTr("No requests seen yet. Reload the page to list them."); font.pixelSize: Theme.small; color: Theme.textFaint }
        Column {
            width: parent.width; visible: panel.granted.length > 0; spacing: 4
            Rectangle { width: parent.width; height: 1; color: Theme.line }
            Repeater {
                model: panel.granted
                Item {
                    id: perm
                    required property var modelData
                    width: parent.width; height: 30
                    AIcon { name: panel.win.permissionIcon(perm.modelData.kind); size: 14; anchors.verticalCenter: parent.verticalCenter }
                    AText { x: 24; height: parent.height; font.pixelSize: Theme.small; text: (perm.modelData.state === "allow" ? qsTr("May %1") : qsTr("May not %1")).arg(Permissions.label(perm.modelData.kind)) }
                    IconButton { anchors.right: parent.right; width: 26; height: 26; iconSize: 13; iconName: "x"; tip: qsTr("Forget, ask again"); onClicked: { Permissions.forget(perm.modelData.profile, perm.modelData.origin, perm.modelData.kind); panel.touched = true; } }
                }
            }
        }
        AButton { visible: panel.touched; width: parent.width; kind: "primary"; iconName: "rotate-cw"; text: qsTr("Reload to apply"); onClicked: panel.reload() }
    }
}
