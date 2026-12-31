// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma Singleton
import QtQuick
import Aether.Core

// The design tokens. Components use these names only, never raw values.
QtObject {
    id: theme

    readonly property bool dark: Prefs.theme === "auto" ? Desktop.dark : Prefs.theme !== "light"
    onDarkChanged: App.setTheme(dark)
    Component.onCompleted: { App.setTheme(dark); look(); }

    // ---- the desktop ----
    readonly property bool wantsDesktop: Prefs.colours === "wallpaper" || Prefs.backdrop === "wallpaper"
    onWantsDesktopChanged: look()
    function look() { if (wantsDesktop) Desktop.refresh(); }
    // Colours that are followed go before those of a workspace.
    readonly property bool follows: Prefs.colours === "wallpaper" && Desktop.wallpaper !== "" || Prefs.colours === "desktop" && Desktop.systemAccent.valid
    readonly property color followed: Prefs.colours === "wallpaper" ? Desktop.accent : Desktop.systemAccent
    readonly property string backdropFile: Prefs.backdrop === "wallpaper" ? Desktop.wallpaper : Prefs.backdrop === "picture" ? Prefs.backdropPicture : ""
    readonly property string backdropSource: backdropFile ? "image://blurred/" + Math.round(Prefs.backdropBlur) + "/" + encodeURIComponent(backdropFile) + "?" + Desktop.revision : ""

    // Set by the active window from its workspace.
    property color workspaceAccent: Prefs.accent
    property color accent: follows ? followed : Prefs.workspaceAccents ? workspaceAccent : Prefs.accent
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
    readonly property bool toned: Prefs.colours === "wallpaper" && Desktop.wallpaper !== ""
    Behavior on accent { enabled: theme.settled && theme.moving; ColorAnimation { duration: theme.slow } }
    Behavior on base { enabled: theme.settled && theme.moving; ColorAnimation { duration: theme.slow } }
    property color base: dark ? (toned ? Desktop.darkTone : Prefs.surfaceColor) : toned ? Desktop.lightTone : Prefs.lightColor
    function lift(amount) { return Qt.tint(base, Qt.rgba(0.74, 0.73, 0.86, amount)); }
    readonly property color chrome: Qt.alpha(base, glass ? Prefs.glassOpacity : 1)
    readonly property color page: dark ? lift(0.028) : Qt.tint(base, "#a6ffffff")
    // The page of our own pages: a pane of the same glass, or solid.
    readonly property bool glassy: Prefs.glassPages && !strong && (glass || backdropFile !== "")
    readonly property color sheet: glassy ? Qt.alpha(page, dark ? 0.5 : 0.62) : page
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
    // Frosted glass, where something is behind it: menus, panels, the new tab page.
    readonly property bool frosted: Prefs.frost && !strong
    readonly property color frostTint: Qt.alpha(dark ? Qt.tint(base, "#14ffffff") : "#ffffff", Prefs.glassTint)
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
    readonly property string sans: Prefs.font || "Inter"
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
    readonly property int control: Prefs.density === "compact" ? 30 : Prefs.density === "roomy" ? 38 : 34
    readonly property int bar: Prefs.density === "compact" ? 44 : Prefs.density === "roomy" ? 58 : 50 // the toolbar

    // Motion; all zero when animations are off.
    readonly property bool moving: Prefs.animations && !App.reducedMotion
    // How things move: gently, with a small spring, or calmly (most only fade).
    readonly property int ease: Easing.OutQuint
    readonly property int pop: Prefs.motionStyle === "lively" ? Easing.OutBack : Easing.OutQuint
    readonly property real bounce: 1.4
    readonly property real travel: moving && Prefs.motionStyle !== "fade" ? 1 : 0
    function shrunk(scale) { return 1 - (1 - scale) * travel; } // the size something grows from
    property bool settled: false // the first window stands; from now on changes may move
    readonly property Timer settling: Timer { interval: 900; running: true; onTriggered: theme.settled = true }
    readonly property int fast: moving ? Math.round(120 * Prefs.motion) : 0
    readonly property int normal: moving ? Math.round(220 * Prefs.motion) : 0
    readonly property int slow: moving ? Math.round(380 * Prefs.motion) : 0

    readonly property var accents: ["#8b5cf6", "#6366f1", "#3b82f6", "#06b6d4", "#10b981", "#f59e0b", "#f43f5e", "#ec4899"]

    readonly property var surfaces: [
        { name: qsTr("Charcoal"), color: "#0c0c10" }, { name: qsTr("Obsidian"), color: "#0b0a10" }, { name: qsTr("Black"), color: "#000000" }, { name: qsTr("Midnight"), color: "#070b16" },
        { name: qsTr("Graphite"), color: "#101113" }, { name: qsTr("Forest"), color: "#08100c" }, { name: qsTr("Plum"), color: "#130a14" }, { name: qsTr("Slate"), color: "#12171f" }]

    // Whole looks; each one only sets what can also be set one by one.
    readonly property var looks: [
        { name: qsTr("Aether"), theme: "dark", accent: "#8b5cf6", surfaceColor: "#0c0c10", scene: "horizon" },
        { name: qsTr("Midnight"), theme: "dark", accent: "#3b82f6", surfaceColor: "#070b16", scene: "aurora" },
        { name: qsTr("Ember"), theme: "dark", accent: "#f59e0b", surfaceColor: "#101113", scene: "dawn" },
        { name: qsTr("Moss"), theme: "dark", accent: "#10b981", surfaceColor: "#08100c", scene: "peaks" },
        { name: qsTr("Redline"), theme: "dark", accent: "#ff2d55", surfaceColor: "#100609", scene: "dawn" },
        { name: qsTr("Neon"), theme: "dark", accent: "#00e5ff", surfaceColor: "#0a0618", scene: "aurora" },
        { name: qsTr("Synthwave"), theme: "dark", accent: "#ff4fd8", surfaceColor: "#160a26", scene: "horizon" },
        { name: qsTr("Reactor"), theme: "dark", accent: "#a3ff12", surfaceColor: "#0a0f06", scene: "peaks" },
        { name: qsTr("Fjord"), theme: "dark", accent: "#7fb7d6", surfaceColor: "#141a22", scene: "peaks" },
        { name: qsTr("Velvet"), theme: "dark", accent: "#e0709b", surfaceColor: "#170b13", scene: "dawn" },
        { name: qsTr("Copper"), theme: "dark", accent: "#d98a5b", surfaceColor: "#15100c", scene: "horizon" },
        { name: qsTr("Lagoon"), theme: "dark", accent: "#2dd4bf", surfaceColor: "#06131a", scene: "aurora" },
        { name: qsTr("Ink"), theme: "dark", accent: "#6366f1", surfaceColor: "#000000", scene: "plain" },
        { name: qsTr("Steel"), theme: "dark", accent: "#94a3b8", surfaceColor: "#0f1216", scene: "plain" },
        { name: qsTr("Daylight"), theme: "light", accent: "#8b5cf6", lightColor: "#e9e8f0", scene: "dawn" },
        { name: qsTr("Blossom"), theme: "light", accent: "#e0568f", lightColor: "#f3e6ec", scene: "aurora" },
        { name: qsTr("Mint"), theme: "light", accent: "#0f9f7a", lightColor: "#e3f0ea", scene: "peaks" },
        { name: qsTr("Sky"), theme: "light", accent: "#2f7fe0", lightColor: "#e4ecf6", scene: "aurora" },
        { name: qsTr("Paper"), theme: "light", accent: "#a5673f", lightColor: "#f1ebe1", scene: "plain" }]
    function isLook(l) { return Object.keys(l).every(k => k === "name" || Prefs[k] === l[k]) && Prefs.colours === "own"; }
    function putOn(l) { for (const k in l) if (k !== "name") Prefs.set(k, l[k]); Prefs.set("colours", "own"); }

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
