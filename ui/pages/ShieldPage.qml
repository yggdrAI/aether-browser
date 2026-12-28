// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

APage {
    id: page
    title: qsTr("AETHER Shield")
    note: qsTr("Checks every request a page makes, before it leaves your computer.")
    readonly property string part: tab?.pagePart || "overview"
    function show(p) { win.tabs.set(tab.tabId, "url", "aether://shield/" + p); }
    readonly property var names: ({ malware: qsTr("Dangerous sites"), ads: qsTr("Advertising"), trackers: qsTr("Trackers"), social: qsTr("Social tracking"), scripts: qsTr("Scripts by policy"), rules: qsTr("Your site rules"), custom: qsTr("Your filter rules"), popups: qsTr("Pop-ups"), redirects: qsTr("Redirects") })

    ASegments {
        value: page.part
        options: [{ value: "overview", label: qsTr("Overview"), icon: "activity" }, { value: "sites", label: qsTr("Sites"), icon: "sliders-horizontal" }, { value: "lists", label: qsTr("Filter lists"), icon: "list-filter" }, { value: "rules", label: qsTr("Own rules"), icon: "pencil" }, { value: "log", label: qsTr("Activity"), icon: "layers" }]
        onPicked: v => page.show(v)
    }
    Loader {
        width: parent.width
        sourceComponent: ({ overview: overview, sites: sites, lists: lists, rules: rules, log: log })[page.part] ?? overview
    }

    Component {
        id: overview
        Column {
            spacing: Theme.gap4
            readonly property var t: Shield.totals
            Flow {
                width: parent.width; spacing: Theme.gap3
                readonly property int columns: width < 760 ? 2 : 4
                readonly property real cell: Math.floor((width - (columns - 1) * spacing) / columns)
                StatTile { width: parent.cell; iconName: "shield-check"; label: qsTr("Blocked in total"); value: Theme.number(Shield.totals.blocked); note: qsTr("%1 this session").arg(Theme.number(Shield.session.blocked)) }
                StatTile { width: parent.cell; iconName: "ban"; label: qsTr("Advertising"); value: Theme.number(Shield.totals.ads); note: qsTr("%1 this session").arg(Theme.number(Shield.session.ads)) }
                StatTile { width: parent.cell; iconName: "eye-off"; label: qsTr("Trackers"); value: Theme.number(Shield.totals.trackers + Shield.totals.social); note: qsTr("%1 this session").arg(Theme.number(Shield.session.trackers + Shield.session.social)) }
                StatTile { width: parent.cell; iconName: "file-code"; label: qsTr("Scripts"); value: Theme.number(Shield.totals.scripts); note: qsTr("stopped by script policy") }
            }
            ACard {
                width: parent.width; title: qsTr("Protection for all sites")
                ASettingRow {
                    label: qsTr("Level")
                    note: Prefs.shieldLevel === "off" ? qsTr("Nothing is filtered, except on sites with a rule of their own.") : Prefs.shieldLevel === "strict" ? qsTr("Also stops every third-party script. Many sites need some of them: allow those in the site panel.") : qsTr("Stops ads, trackers and social buttons. Works with nearly every site.")
                    ASegments { value: Prefs.shieldLevel; options: [{ value: "off", label: qsTr("Off") }, { value: "standard", label: qsTr("Standard") }, { value: "strict", label: qsTr("Strict") }]; onPicked: v => Prefs.set("shieldLevel", v) }
                }
            }
            Row {
                width: parent.width; spacing: Theme.gap4
                ACard { width: (parent.width - parent.spacing) / 2; height: 250; title: qsTr("Blocked per day"); note: qsTr("Last 14 days"); DayBars { width: parent.width; height: 160; values: Shield.revision, Shield.daily(14) } }
                ACard {
                    width: (parent.width - parent.spacing) / 2; height: 250; title: qsTr("Why requests were blocked"); note: qsTr("In total")
                    BarList { width: parent.width; labelWidth: 130; spacing: 0; rows: ["ads", "trackers", "social", "scripts", "rules", "custom", "popups", "malware"].map(k => ({ label: page.names[k], value: Shield.totals[k] })).slice(0, 8) }
                }
            }
            ACard {
                width: parent.width; title: qsTr("Most blocked in this session")
                readonly property var hosts: Shield.revision, Shield.topBlocked(8)
                BarList { visible: parent.parent.hosts.length > 0; width: parent.width; labelWidth: 260; rows: parent.parent.hosts.map(h => ({ label: h.host, value: h.count })) }
                AText { visible: !parent.parent.hosts.length; text: qsTr("Nothing blocked yet."); color: Theme.textFaint }
            }
            ACard {
                width: parent.width; title: qsTr("What the Shield cannot do")
                AText { width: parent.width; wrapMode: Text.Wrap; elide: Text.ElideNone; color: Theme.textMuted; lineHeight: 1.3; text: qsTr("It sees requests, so it can stop any script file. Script written directly into a page is invisible to it; only the JavaScript switch in the site panel covers that, all or nothing. Ads served from the same address as the content, as in some video sites, cannot be told apart and may still appear.") }
            }
        }
    }

    Component {
        id: sites
        Column {
            spacing: Theme.gap4
            readonly property var rules: SiteRules.revision, SiteRules.list()
            ACard {
                width: parent.width; title: qsTr("Rules for sites"); note: qsTr("Made in the site panel, the shield in the address bar. The most specific rule wins. Temporary rules end when AETHER closes.")
                AText { visible: !parent.parent.parent.rules.length; text: qsTr("No rules yet."); color: Theme.textFaint }
                Repeater {
                    model: parent.parent.rules
                    Item {
                        id: rule
                        required property var modelData
                        width: parent.width; height: 36
                        AText { width: 210; height: parent.height; text: rule.modelData.site === "*" ? qsTr("Every site") : rule.modelData.site; font.weight: Font.Medium }
                        AText { x: 220; width: 260; height: parent.height; color: Theme.textMuted; text: ({ shield: qsTr("Shield level"), javascript: qsTr("All JavaScript"), cookies: qsTr("Cookies"), popup: qsTr("Pop-ups") })[rule.modelData.category] ?? (({ "*": qsTr("Everything"), "@1p": qsTr("From the site itself"), "@3p": qsTr("From other sites") })[rule.modelData.target] ?? rule.modelData.target) }
                        AText { x: 490; width: 100; height: parent.height; color: Theme.textFaint; text: rule.modelData.category === "*" || ["shield", "javascript", "cookies", "popup"].includes(rule.modelData.category) ? "" : rule.modelData.category }
                        AIcon { x: 600; name: rule.modelData.action === "allow" ? "check" : rule.modelData.action === "block" || rule.modelData.action === "off" ? "ban" : "shield"; size: 14; anchors.verticalCenter: parent.verticalCenter }
                        AText { x: 622; height: parent.height; text: ({ allow: qsTr("Allowed"), block: qsTr("Blocked"), off: qsTr("Off"), standard: qsTr("Standard"), strict: qsTr("Strict") })[rule.modelData.action] }
                        AText { x: 710; height: parent.height; visible: rule.modelData.temporary; text: qsTr("temporary"); font.pixelSize: Theme.small; color: Theme.textFaint }
                        IconButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } iconName: "x"; tip: qsTr("Remove"); onClicked: SiteRules.remove(rule.modelData.site, rule.modelData.target, rule.modelData.category) }
                    }
                }
                Row { spacing: Theme.gap2; topPadding: 6
                    AButton { text: qsTr("End temporary rules"); onClicked: SiteRules.clearTemporary() }
                    AButton { text: qsTr("Delete all rules"); kind: "danger"; enabled: SiteRules.revision, SiteRules.list().length > 0; onClicked: sure.open(); ADialog { id: sure; title: qsTr("Delete all site rules?"); message: qsTr("Every site goes back to the level for all sites."); confirmText: qsTr("Delete"); danger: true; onConfirmed: SiteRules.clearAll() } }
                }
            }
        }
    }

    Component {
        id: lists
        Column {
            spacing: Theme.gap4
            ACard {
                width: parent.width; title: qsTr("Filter lists"); note: qsTr("%1 rules active").arg(Theme.number(FilterLists.ruleCount))
                Repeater {
                    model: FilterLists
                    Item {
                        id: list
                        required property string listId
                        required property string title
                        required property string url
                        required property string category
                        required property bool listEnabled
                        required property bool builtin
                        required property var updated
                        required property int rules
                        required property string error
                        required property bool updating
                        width: parent.width; height: error ? 72 : 54
                        Column {
                            anchors.verticalCenter: parent.verticalCenter; width: parent.width - 110; spacing: 2
                            AText { width: parent.width; text: list.title; font.weight: Font.Medium }
                            AText { width: parent.width; font.pixelSize: Theme.small; color: Theme.textFaint; text: page.names[list.category] + "  ·  " + (list.updating ? qsTr("updating…") : !isNaN(list.updated) && list.rules ? qsTr("%1 rules, updated %2").arg(Theme.number(list.rules)).arg(list.updated.toLocaleString(Qt.locale(), Locale.ShortFormat)) : qsTr("not downloaded yet")) + "  ·  " + Theme.bareHost(list.url) }
                            AText { width: parent.width; visible: list.error !== ""; font.pixelSize: Theme.small; color: Theme.warning; text: qsTr("Last update failed: %1").arg(list.error) }
                        }
                        Row { anchors { right: parent.right; verticalCenter: parent.verticalCenter } spacing: 8
                            IconButton { visible: !list.builtin; iconName: "trash-2"; tip: qsTr("Remove"); onClicked: FilterLists.removeList(list.listId) }
                            ASwitch { anchors.verticalCenter: parent.verticalCenter; on: list.listEnabled; Accessible.name: list.title; onFlipped: v => FilterLists.setEnabled(list.listId, v) } }
                    }
                }
                AButton { text: FilterLists.busy ? qsTr("Updating…") : qsTr("Update now"); iconName: "refresh-cw"; enabled: !FilterLists.busy; onClicked: FilterLists.updateAll() }
            }
            ACard {
                width: parent.width; title: qsTr("Add a list")
                note: qsTr("A list can block and hide things, and it can also exempt sites from blocking. Add only lists you trust. Lists cannot run code: rules that would are ignored, and a download that does not look like a filter list is refused.")
                Row { spacing: Theme.gap2; width: parent.width
                    AField { id: address; width: parent.width - 330; placeholderText: "https://…/list.txt"; failed: problem.text !== ""; onTextEdited: problem.text = "" }
                    ASelect { id: kind; width: 180; value: "ads"; options: [{ value: "ads", label: qsTr("Advertising") }, { value: "trackers", label: qsTr("Trackers") }, { value: "social", label: qsTr("Social tracking") }]; onPicked: v => value = v }
                    AButton { text: qsTr("Add"); kind: "primary"; onClicked: { problem.text = FilterLists.addList(address.text, kind.value); if (!problem.text) address.clear(); } }
                }
                AText { id: problem; visible: text !== ""; color: Theme.bad; font.pixelSize: Theme.small }
            }
            ACard {
                width: parent.width; title: qsTr("Behaviour")
                SwitchRow { label: qsTr("Update lists automatically"); pref: "autoUpdateLists" }
                ASettingRow { label: qsTr("Update every"); ASelect { value: Prefs.updateHours; options: [{ value: 24, label: qsTr("day") }, { value: 96, label: qsTr("4 days") }, { value: 168, label: qsTr("week") }]; onPicked: v => Prefs.set("updateHours", v) } }
                SwitchRow { label: qsTr("Hide empty spaces where ads were"); note: qsTr("Applies the hiding rules of the lists."); pref: "cosmeticFiltering" }
                SwitchRow { label: qsTr("Block pop-ups"); note: qsTr("Windows that a page opens without your click, and known advertising windows."); pref: "blockPopups" }
                SwitchRow { label: qsTr("Stop redirects to known ad sites"); pref: "blockRedirects" }
            }
        }
    }

    Component {
        id: rules
        ACard {
            width: parent?.width ?? 0; title: qsTr("Own filter rules"); note: qsTr("One rule per line in the usual filter syntax. They come before all lists, and an exception here (@@) overrides every list.")
            Rectangle {
                width: parent.width; height: 340; radius: Theme.radius; color: Theme.field; border.color: editor.activeFocus ? Theme.accentLine : Theme.line
                Flickable {
                    anchors { fill: parent; margins: 10 }
                    contentHeight: editor.contentHeight; clip: true
                    TextEdit {
                        id: editor
                        width: parent.width; height: Math.max(320, contentHeight)
                        text: FilterLists.customRules
                        color: Theme.text; selectionColor: Theme.accent; selectByMouse: true; textFormat: TextEdit.PlainText
                        font { family: Theme.mono; pixelSize: Theme.body }
                        readonly property var bad: FilterLists.checkRules(text)
                    }
                }
                AText { visible: !editor.text; x: 12; y: 10; font.family: Theme.mono; color: Theme.textFaint; elide: Text.ElideNone; text: "||ads.example.com^\nexample.com##.banner\n@@||cdn.example.com^$script\n! " + qsTr("a comment") }
            }
            AText { visible: editor.bad.length > 0; color: Theme.warning; font.pixelSize: Theme.small; width: parent.width; text: qsTr("Not a valid rule, will be ignored: ") + editor.bad.slice(0, 4).map(b => qsTr("line %1").arg(b.line)).join(", ") }
            AButton { text: qsTr("Save"); kind: "primary"; enabled: editor.text !== FilterLists.customRules; onClicked: { const e = FilterLists.saveCustomRules(editor.text); page.win.toast(e || qsTr("Rules saved. They apply when a page is reloaded."), e ? "warning" : "good"); } }
        }
    }

    Component {
        id: log
        ACard {
            id: activity
            property string filter: "blocked"
            width: parent?.width ?? 0; title: qsTr("Recent requests"); note: qsTr("The last few hundred, kept in memory only. Private windows are never listed.")
            Item { width: parent.width; height: 34
                ASegments { value: activity.filter; options: [{ value: "blocked", label: qsTr("Blocked") }, { value: "script", label: qsTr("Scripts") }, { value: "", label: qsTr("All") }]; onPicked: v => activity.filter = v }
                AButton { anchors.right: parent.right; text: qsTr("Clear"); onClicked: Shield.clearLog() } }
            readonly property var entries: Shield.revision, Shield.log(filter, 120)
            AText { visible: !activity.entries.length; text: qsTr("Nothing here yet."); color: Theme.textFaint }
            Repeater {
                model: activity.entries
                Item {
                    id: entry
                    required property var modelData
                    width: parent.width; height: 28
                    HoverHandler { id: over }
                    AText { width: 60; height: parent.height; text: Qt.formatTime(entry.modelData.time, "HH:mm:ss"); font.pixelSize: Theme.small; color: Theme.textFaint }
                    AIcon { x: 68; anchors.verticalCenter: parent.verticalCenter; size: 13; name: entry.modelData.blocked ? "ban" : "check"; color: entry.modelData.blocked ? Theme.bad : Theme.textFaint }
                    AText { x: 90; width: 270; height: parent.height; text: entry.modelData.host; font.pixelSize: Theme.small; elide: Text.ElideMiddle }
                    AText { x: 370; width: 70; height: parent.height; text: entry.modelData.category; font.pixelSize: Theme.small; color: Theme.textMuted }
                    AText { x: 450; width: 150; height: parent.height; text: entry.modelData.blocked ? page.names[entry.modelData.reason] : qsTr("allowed"); font.pixelSize: Theme.small; color: Theme.textMuted }
                    AText { x: 610; width: parent.width - x; height: parent.height; text: qsTr("on %1").arg(entry.modelData.site); font.pixelSize: Theme.small; color: Theme.textFaint }
                    ATooltip { visible: over.hovered; delay: 700; text: entry.modelData.url.slice(0, 200) }
                }
            }
        }
    }
}
