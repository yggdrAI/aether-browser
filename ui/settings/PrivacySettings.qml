// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    ACard {
        width: parent.width; title: qsTr("Connections")
        SwitchRow { label: qsTr("Always try HTTPS first"); note: qsTr("If a site offers no encryption, AETHER asks before using HTTP. Devices in your own network are left alone."); pref: "httpsFirst" }
        SwitchRow { label: qsTr("Block third-party cookies"); note: qsTr("Sites can then not follow you through content embedded elsewhere. Exceptions can be made per site."); pref: "blockThirdPartyCookies" }
        SwitchRow { label: qsTr("Tell sites not to sell or share my data"); note: qsTr("Sends the Global Privacy Control signal. Whether a site respects it is up to the site and the law."); pref: "globalPrivacyControl" }
        SwitchRow { label: qsTr("Hide local addresses in video calls"); note: qsTr("WebRTC may use public network interfaces only."); pref: "webrtcPublicOnly" }
    }
    ACard {
        id: dns
        readonly property var providers: App.dnsProviders()
        width: parent.width; title: qsTr("Name lookups (DNS)"); note: qsTr("Encrypted lookups hide the names of sites from your network and are often much faster than a router. The provider sees them instead.")
        ASettingRow { label: qsTr("Encrypted DNS"); note: Prefs.dnsMode === "strict" ? qsTr("Sites do not open if the provider cannot be reached.") : Prefs.dnsMode === "system" ? qsTr("AETHER uses the server your network or system names.") : qsTr("Uses your network's server if the provider cannot be reached.")
            ASegments { value: Prefs.dnsMode; options: [{ value: "secure", label: qsTr("On") }, { value: "strict", label: qsTr("Always") }, { value: "system", label: qsTr("Off") }]; onPicked: v => Prefs.set("dnsMode", v) } }
        ASettingRow { visible: Prefs.dnsMode !== "system"; label: qsTr("Provider"); note: dns.providers.find(p => p.value === Prefs.dnsProvider)?.note ?? ""
            ASelect { implicitWidth: 230; value: Prefs.dnsProvider; options: dns.providers.concat([{ value: "custom", label: qsTr("Own address") }]); onPicked: v => Prefs.set("dnsProvider", v) } }
        ASettingRow { visible: Prefs.dnsMode !== "system" && Prefs.dnsProvider === "custom"; label: qsTr("Address")
            AField { implicitWidth: 320; placeholderText: "https://example.com/dns-query"; text: Prefs.dnsCustom; failed: text !== "" && !/^https:\/\/[^\s\/]+\//.test(text); onEditingFinished: if (!failed) Prefs.set("dnsCustom", text.trim()) } }
    }
    ACard {
        width: parent.width; title: qsTr("Private windows"); note: qsTr("Every private window has cookies and data of its own, kept in memory only and gone when it closes. Your network and the sites still see your address.")
        SwitchRow { label: qsTr("Strict Shield"); note: qsTr("Blocks scripts of other sites. More private, but some pages will not work without an exception."); pref: "privateStrict" }
        SwitchRow { label: qsTr("Hide pages while I use another program"); pref: "privateVeil" }
        ASettingRow { label: qsTr("Close when unused"); note: qsTr("Counts while the window is not in front."); ASelect { implicitWidth: 190; value: Prefs.privateMinutes; options: [0, 5, 15, 30, 60].map(m => ({ value: m, label: m ? qsTr("After %1 minutes").arg(m) : qsTr("Never") })); onPicked: v => Prefs.set("privateMinutes", v) } }
        ASettingRow { label: qsTr("Search with"); ASelect { implicitWidth: 190; value: Prefs.privateEngine; options: [{ value: "", label: qsTr("As in other windows") }].concat(Array.from(Address.engines).map(e => ({ value: e.id, label: e.name }))); onPicked: v => Prefs.set("privateEngine", v) } }
    }
    ACard {
        width: parent.width; title: qsTr("Tracking")
        SwitchRow { label: qsTr("Remove tracking codes from links"); note: qsTr("For example utm_source and fbclid."); pref: "cleanLinks" }
        SwitchRow { label: qsTr("Make this browser harder to recognise"); note: qsTr("Changes canvas and audio results slightly for each site and gives common instead of exact hardware details. Helps against fingerprinting, but cannot prevent it."); pref: "fingerprintProtection" }
        SwitchRow { label: qsTr("Hide where a request to another site came from"); note: qsTr("Sends no referrer to other sites. Some video players and payments then refuse to work."); pref: "trimReferrer" }
        SwitchRow { label: qsTr("Delete cookies of trackers"); note: qsTr("Every hour, if you never visited their site."); pref: "purgeTrackers" }
        SwitchRow { label: qsTr("Warn about dangerous sites"); note: qsTr("Uses a downloaded list. Addresses you visit are not sent anywhere."); pref: "blockDangerous" }
    }
    ACard {
        width: parent.width; title: qsTr("History")
        SwitchRow { label: qsTr("Remember visited pages"); pref: "saveHistory" }
        ASettingRow { label: qsTr("Forget after"); ASelect { value: Prefs.historyDays; options: [{ value: 7, label: qsTr("7 days") }, { value: 30, label: qsTr("30 days") }, { value: 90, label: qsTr("90 days") }, { value: 365, label: qsTr("1 year") }, { value: 0, label: qsTr("Never") }]; onPicked: v => Prefs.set("historyDays", v) } }
        SwitchRow { label: qsTr("Delete everything on exit"); note: qsTr("History, cookies, cache and site data. Bookmarks, settings and open tabs stay."); pref: "clearOnExit" }
    }
    ACard {
        width: parent.width; title: qsTr("Delete browsing data")
        component Choice: Item {
            property alias text: label.text
            property bool on: true
            width: parent.width; height: 34
            AText { id: label; height: parent.height }
            ASwitch { anchors { right: parent.right; verticalCenter: parent.verticalCenter } on: parent.on; Accessible.name: label.text; onFlipped: v => parent.on = v }
        }
        Choice { id: history; text: qsTr("History") }
        Choice { id: cookies; text: qsTr("Cookies (signs you out of sites)") }
        Choice { id: cache; text: qsTr("Cached files") }
        Choice { id: data; text: qsTr("Data stored by sites (happens at the next start)") }
        Choice { id: grants; text: qsTr("Site permissions"); on: false }
        Row { spacing: Theme.gap2
            AButton { text: qsTr("Delete now"); kind: "danger"; iconName: "trash-2"; onClicked: sure.open() }
            AButton { visible: Profiles.names, Profiles.wipePending(); text: qsTr("Restart now to finish"); iconName: "rotate-cw"; onClicked: App.restart() } }
        ADialog {
            id: sure; title: qsTr("Delete the selected data?"); message: qsTr("This covers all profiles and cannot be undone."); confirmText: qsTr("Delete"); danger: true
            onConfirmed: {
                if (history.on) Library.clearHistory(0);
                if (cookies.on) Profiles.clearCookies();
                if (cache.on) Profiles.clearCache();
                if (data.on) Profiles.clearSiteDataAtNextStart();
                if (grants.on) Permissions.clear();
                section.win.toast(data.on ? qsTr("Deleted. Site data goes at the next start.") : qsTr("Deleted"), "good");
            }
        }
    }
    ACard {
        width: parent.width; title: qsTr("What sites may ask for"); note: qsTr("“Block” refuses without asking. Sites you already decided about keep their setting.")
        Repeater {
            model: [["Camera", qsTr("Camera")], ["Microphone", qsTr("Microphone")], ["Location", qsTr("Location")], ["Notifications", qsTr("Notifications")], ["Screen", qsTr("Screen sharing")], ["Clipboard", qsTr("Reading the clipboard")], ["Fonts", qsTr("List of installed fonts")]]
            ASettingRow {
                id: perm
                required property var modelData
                label: modelData[1]
                ASegments { value: Prefs["perm" + perm.modelData[0]]; options: [{ value: "ask", label: qsTr("Ask") }, { value: "block", label: qsTr("Block") }]; onPicked: v => Prefs.set("perm" + perm.modelData[0], v) }
            }
        }
    }
    ACard {
        id: granted
        readonly property var list: Permissions.revision, Permissions.list()
        width: parent.width; title: qsTr("Decisions per site")
        AText { visible: !granted.list.length; text: qsTr("None yet."); color: Theme.textFaint }
        Repeater {
            model: granted.list
            Item {
                id: row
                required property var modelData
                width: parent.width; height: 34
                AText { width: Math.min(300, parent.width * 0.48); height: parent.height; text: row.modelData.origin }
                AText { x: Math.min(310, parent.width * 0.5); width: parent.width - x - 40; height: parent.height; color: Theme.textMuted; text: (row.modelData.state === "allow" ? qsTr("May %1") : qsTr("May not %1")).arg(Permissions.label(row.modelData.kind)) }
                IconButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } iconName: "x"; tip: qsTr("Forget"); onClicked: Permissions.forget(row.modelData.profile, row.modelData.origin, row.modelData.kind) }
            }
        }
    }
}
