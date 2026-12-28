// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma Singleton
import QtQuick
import Aether.Core

// The design tokens. Components use these names only, never raw values.
QtObject {
    id: theme

    readonly property bool dark: Prefs.theme !== "light"
    onDarkChanged: App.setTheme(dark)
    Component.onCompleted: App.setTheme(dark)

    // Set by the active window from its workspace.
    property color workspaceAccent: Prefs.accent
    readonly property color accent: Prefs.workspaceAccents ? workspaceAccent : Prefs.accent
    readonly property color accentCool: Qt.hsva((accent.hsvHue - 0.09 + 1) % 1, accent.hsvSaturation, accent.hsvValue, 1)
    readonly property color accentSoft: Qt.alpha(accent, dark ? 0.18 : 0.14)
    readonly property color accentLine: Qt.alpha(accent, 0.55)
    // Accent as text: lifted or lowered until it reads on the surfaces.
    readonly property color accentText: dark ? Qt.tint(accent, "#66ffffff") : Qt.darker(accent, 1.45)
    readonly property color accentInk: accent.r * 0.299 + accent.g * 0.587 + accent.b * 0.114 > 0.62 ? Qt.rgba(0.08, 0.07, 0.11, 1) : Qt.rgba(1, 1, 1, 1)

    readonly property bool strong: Prefs.highContrast
    // A setting the user just searched for; its row lights up.
    property string wanted: ""

    // Surfaces, from back to front.
    readonly property bool glass: Prefs.translucent
    readonly property color base: dark ? Prefs.surfaceColor : "#e9e8f0"
    function lift(amount) { return Qt.tint(base, Qt.rgba(0.74, 0.73, 0.86, amount)); }
    readonly property color chrome: Qt.alpha(base, glass ? Prefs.glassOpacity : 1)
    readonly property color page: dark ? lift(0.028) : "#f7f6fb"
    readonly property color card: dark ? lift(0.062) : "#ffffff"
    readonly property color raised: dark ? lift(0.115) : "#ffffff"
    readonly property color field: dark ? Qt.alpha("#ffffff", 0.055) : Qt.alpha("#17132b", 0.06)
    readonly property color hover: dark ? Qt.alpha("#ffffff", 0.07) : Qt.alpha("#17132b", 0.06)
    readonly property color pressed: dark ? Qt.alpha("#ffffff", 0.12) : Qt.alpha("#17132b", 0.11)
    readonly property color line: dark ? Qt.alpha("#ffffff", strong ? 0.28 : 0.08) : Qt.alpha("#17132b", strong ? 0.45 : 0.11)
    readonly property color lineStrong: dark ? Qt.alpha("#ffffff", strong ? 0.5 : 0.16) : Qt.alpha("#17132b", strong ? 0.7 : 0.20)
    // Glass: light falls on it from above, so the top is brighter and has a fine edge.
    readonly property color glassTop: dark ? Qt.alpha("#ffffff", 0.062) : Qt.alpha("#ffffff", 0.96)
    readonly property color glassBottom: dark ? Qt.alpha("#ffffff", 0.026) : Qt.alpha("#ffffff", 0.80)
    readonly property color glassHover: dark ? Qt.alpha("#ffffff", 0.10) : "#ffffff"
    readonly property color shine: dark ? Qt.alpha("#ffffff", strong ? 0 : 0.17) : Qt.alpha("#ffffff", 0.9)
    readonly property color glow: Qt.alpha(accent, dark ? 0.20 : 0.14)
    readonly property color glowCool: Qt.alpha(accentCool, dark ? 0.11 : 0.10)
    // Parts of a whole in charts, in this order; checked for colour blindness.
    readonly property var series: dark ? ["#8b6cf0", "#199e96", "#c98500", "#d55181"] : ["#6d4be0", "#0e8f86", "#b86e00", "#c23a6b"]
    readonly property color scrim: Qt.alpha("#050409", 0.55)
    readonly property color shadow: Qt.alpha("#000000", dark ? 0.55 : 0.22)

    readonly property color text: dark ? "#f0eef8" : "#1a1726"
    readonly property color textMuted: strong ? text : dark ? "#aaa5bd" : "#5a5570"
    readonly property color textFaint: strong ? (dark ? "#cfcbe0" : "#3c3850") : dark ? "#847f98" : "#716c86"

    // State colours; always used together with an icon or a word.
    readonly property color good: dark ? "#4ade80" : "#15803d"
    readonly property color warning: dark ? "#fbbf24" : "#a15c07"
    readonly property color bad: dark ? "#fb7185" : "#be123c"

    // Type
    readonly property string sans: "Inter"
    readonly property string mono: "monospace"
    readonly property int tiny: Math.round(11 * Prefs.textScale)
    readonly property int small: Math.round(12 * Prefs.textScale)
    readonly property int body: Math.round(13 * Prefs.textScale)
    readonly property int title: Math.round(16 * Prefs.textScale)
    readonly property int large: Math.round(20 * Prefs.textScale)
    readonly property int heading: Math.round(28 * Prefs.textScale)
    readonly property int hero: Math.round(44 * Prefs.textScale)

    // Spacing and shape
    readonly property int gap1: 4
    readonly property int gap2: 8
    readonly property int gap3: 12
    readonly property int gap4: 16
    readonly property int gap5: 24
    readonly property int gap6: 40
    readonly property real bend: Prefs.corners === "square" ? 0.25 : Prefs.corners === "soft" ? 0.6 : 1
    readonly property int radiusSmall: Math.round(8 * bend)
    readonly property int radius: Math.round(11 * bend)
    readonly property int radiusLarge: Math.round(18 * bend)
    readonly property int radiusSheet: Math.round(14 * bend) // the page itself
    readonly property int control: 34

    // Motion; all zero when animations are off.
    readonly property bool moving: Prefs.animations && !App.reducedMotion
    readonly property int ease: Easing.OutQuint
    readonly property int fast: moving ? 120 : 0
    readonly property int normal: moving ? 220 : 0
    readonly property int slow: moving ? 380 : 0

    readonly property var accents: ["#8b5cf6", "#6366f1", "#3b82f6", "#06b6d4", "#10b981", "#f59e0b", "#f43f5e", "#ec4899"]

    readonly property var surfaces: [
        { name: qsTr("Charcoal"), color: "#0c0c10" }, { name: qsTr("Obsidian"), color: "#0b0a10" }, { name: qsTr("Black"), color: "#000000" }, { name: qsTr("Midnight"), color: "#070b16" },
        { name: qsTr("Graphite"), color: "#101113" }, { name: qsTr("Forest"), color: "#08100c" }, { name: qsTr("Plum"), color: "#130a14" }, { name: qsTr("Slate"), color: "#12171f" }]

    // Whole looks; each one only sets what can also be set one by one.
    readonly property var looks: [
        { name: qsTr("Aether"), theme: "dark", accent: "#8b5cf6", surfaceColor: "#0c0c10", scene: "horizon" },
        { name: qsTr("Midnight"), theme: "dark", accent: "#3b82f6", surfaceColor: "#070b16", scene: "horizon" },
        { name: qsTr("Ember"), theme: "dark", accent: "#f59e0b", surfaceColor: "#101113", scene: "dawn" },
        { name: qsTr("Moss"), theme: "dark", accent: "#10b981", surfaceColor: "#08100c", scene: "dawn" },
        { name: qsTr("Ink"), theme: "dark", accent: "#6366f1", surfaceColor: "#000000", scene: "plain" },
        { name: qsTr("Daylight"), theme: "light", accent: "#8b5cf6", surfaceColor: "#0c0c10", scene: "dawn" }]

    function bytes(n) {
        if (!(n > 0)) return "0 MB";
        if (n < 1e6) return Math.max(1, Math.round(n / 1e3)) + " KB";
        if (n < 1e9) return (n / 1e6).toFixed(n < 1e7 ? 1 : 0) + " MB";
        return (n / 1e9).toFixed(2) + " GB";
    }
    function number(n) { return Number(n || 0).toLocaleString(Qt.locale(), "f", 0); }
    function hostColor(host) {
        let h = 0;
        for (let i = 0; i < host.length; ++i) h = (h * 31 + host.charCodeAt(i)) % 360;
        return Qt.hsla(h / 360, 0.45, dark ? 0.42 : 0.5, 1);
    }
    function bareHost(url) { return String(url).replace(/^[a-z-]+:\/\/(www\.)?/, "").replace(/[/?#:].*$/, ""); }
}
