// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import Aether.Core
import Aether.UI

// Backgrounds of the new tab page. Drawn once, nothing in them moves.
Item {
    id: scene
    property string kind: Prefs.scene
    readonly property bool big: width > 500
    readonly property real unit: height / 860
    clip: true
    component Light: Glow {
        property real cx: 0.5
        property real cy: 0.5
        property real w: 1
        property real h: 1
        x: scene.width * cx - width / 2; y: scene.height * cy - height / 2; width: scene.width * w; height: scene.height * h
    }
    Loader {
        anchors.fill: parent
        sourceComponent: ({ horizon: horizon, dawn: dawn, aurora: aurora, peaks: peaks, picture: picture })[scene.kind] ?? null
    }
    Image { anchors.fill: parent; visible: !Theme.strong && scene.big && scene.kind !== "picture"; source: "qrc:/grain.png"; fillMode: Image.Tile; opacity: Theme.dark ? 0.7 : 0.4 }

    Component {
        id: horizon
        Item { // the edge of a planet with light behind it
            Light { cy: 0.80; w: 1.5; h: 0.75; color: Qt.alpha(Theme.accent, Theme.dark ? 0.42 : 0.26) }
            Light { cx: 0.72; cy: 0.84; h: 0.6; color: Qt.alpha(Theme.accentCool, Theme.dark ? 0.26 : 0.2) }
            Shape {
                id: arc
                anchors.fill: parent; preferredRendererType: Shape.CurveRenderer
                readonly property real reach: Math.max(scene.width, 900 * scene.unit) * 1.25
                ShapePath {
                    strokeColor: Qt.alpha(Qt.lighter(Theme.accent, 1.5), Theme.dark ? 0.75 : 0.5); strokeWidth: 1.4
                    fillGradient: LinearGradient {
                        y1: scene.height * 0.815; y2: scene.height
                        GradientStop { position: 0; color: Theme.dark ? Qt.darker(Theme.page, 1.35) : Qt.lighter(Theme.page, 1.02) }
                        GradientStop { position: 1; color: Theme.page }
                    }
                    PathAngleArc { centerX: scene.width / 2; centerY: scene.height * 0.815 + arc.reach; radiusX: arc.reach; radiusY: arc.reach; startAngle: 180; sweepAngle: 180 }
                }
            }
        }
    }
    Component {
        id: dawn
        Item {
            Light { cy: 0.72; w: 1.5; h: 1.05; color: Qt.alpha(Theme.accent, Theme.dark ? 0.42 : 0.26) }
            Light { cx: 0.72; cy: 0.84; h: 0.6; color: Qt.alpha(Theme.accentCool, Theme.dark ? 0.26 : 0.2) }
        }
    }
    Component {
        id: aurora
        Item {
            readonly property real k: Theme.dark ? 1 : 0.6
            readonly property color warm: Qt.hsva((Theme.accent.hsvHue + 0.12) % 1, 0.7, 0.95, 1)
            Light { cx: 0.12; cy: 0.12; w: 0.95; h: 1.1; color: Qt.alpha(Theme.accent, 0.50 * parent.k) }
            Light { cx: 0.86; cy: 0.22; w: 0.85; h: 1.0; color: Qt.alpha(Theme.accentCool, 0.42 * parent.k) }
            Light { cx: 0.70; cy: 0.98; w: 1.0; h: 0.95; color: Qt.alpha(parent.warm, 0.34 * parent.k) }
            Light { cx: 0.18; cy: 1.0; w: 0.8; h: 0.8; color: Qt.alpha(Theme.accentCool, 0.30 * parent.k) }
        }
    }
    Component {
        id: peaks
        Item {
            Light { cx: 0.64; cy: 0.52; w: 0.9; h: 0.9; color: Qt.alpha(Theme.accent, Theme.dark ? 0.5 : 0.32) }
            Light { cx: 0.64; cy: 0.52; w: 0.24; h: 0.36; color: Qt.alpha(Qt.lighter(Theme.accent, 1.6), Theme.dark ? 0.5 : 0.4) }
            Repeater {
                model: 4
                Shape {
                    id: ridge
                    required property int index
                    anchors.fill: parent; preferredRendererType: Shape.CurveRenderer
                    function line() {
                        const w = scene.width, h = scene.height, out = [Qt.point(0, h + 2)], n = 96, i = index;
                        for (let s = 0; s <= n; ++s) {
                            const t = s / n * 6.283;
                            const up = Math.sin(t * (1.3 + i * 0.6) + i * 2.1) * 0.05 + Math.sin(t * (3.1 + i) + i) * 0.022 + Math.sin(t * 7.7 + i * 4) * 0.009;
                            out.push(Qt.point(w * s / n, h * (0.60 + i * 0.105 - up)));
                        }
                        out.push(Qt.point(w, h + 2));
                        return out;
                    }
                    ShapePath {
                        strokeWidth: -1
                        fillColor: Qt.tint(Theme.page, Qt.alpha(Theme.dark ? Qt.darker(Theme.accent, 1.7) : Theme.accent, (Theme.dark ? 0.50 : 0.36) - ridge.index * 0.12))
                        PathPolyline { path: ridge.line() }
                    }
                }
            }
        }
    }
    Component {
        id: picture
        Item {
            Image { anchors.fill: parent; source: Prefs.wallpaper ? "file://" + encodeURI(Prefs.wallpaper).replace(/[?#]/g, encodeURIComponent) : ""; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize.width: Math.ceil(Math.max(320, Math.min(3840, scene.width * Screen.devicePixelRatio / 320 * 320))) }
            Rectangle { anchors.fill: parent; color: Theme.page; opacity: Prefs.wallpaperDim }
        }
    }
}
