// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import QtQuick.Shapes

// One measured series over time, with a read-out under the pointer.
Item {
    id: chart
    property var values: []
    property int capacity: 60           // points across the full width
    property int secondsPerPoint: 2
    property var format: v => v.toFixed(1)
    property real floorMax: 1           // the scale never gets smaller than this
    readonly property real peak: Math.max(floorMax, ...values) * 1.15
    readonly property real step: width / (capacity - 1)
    readonly property real plotHeight: height - 16
    readonly property int at: hover.hovered ? Math.max(0, Math.min(values.length - 1, Math.round((hover.point.position.x - originX) / step))) : -1
    readonly property real originX: width - (values.length - 1) * step
    function yOf(v) { return plotHeight * (1 - v / peak); }
    implicitHeight: 120

    Repeater {
        model: 3
        Rectangle { required property int index; width: chart.width; height: 1; y: chart.plotHeight * index / 2; color: Theme.line; opacity: 0.7 }
    }
    AText { text: chart.format(chart.peak); font.pixelSize: Theme.tiny; color: Theme.textFaint; y: 2 }
    AText { anchors { left: parent.left; bottom: parent.bottom } text: qsTr("%1 min ago").arg(Math.round(chart.capacity * chart.secondsPerPoint / 60)); font.pixelSize: Theme.tiny; color: Theme.textFaint }
    AText { anchors { right: parent.right; bottom: parent.bottom } text: qsTr("now"); font.pixelSize: Theme.tiny; color: Theme.textFaint }
    Shape {
        anchors.fill: parent
        visible: chart.values.length > 1
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: Theme.accentText; strokeWidth: 2; fillColor: "transparent"
            joinStyle: ShapePath.RoundJoin; capStyle: ShapePath.RoundCap
            PathPolyline { path: chart.values.map((v, i) => Qt.point(chart.originX + i * chart.step, chart.yOf(v))) }
        }
        ShapePath {
            strokeWidth: 0; strokeColor: "transparent"
            fillGradient: LinearGradient { y1: 0; y2: chart.plotHeight; GradientStop { position: 0; color: Qt.alpha(Theme.accent, 0.34) } GradientStop { position: 1; color: Qt.alpha(Theme.accent, 0) } }
            PathPolyline {
                path: chart.values.length < 2 ? [] : [Qt.point(chart.originX, chart.plotHeight), ...chart.values.map((v, i) => Qt.point(chart.originX + i * chart.step, chart.yOf(v))), Qt.point(chart.width, chart.plotHeight)]
            }
        }
    }
    HoverHandler { id: hover }
    Rectangle { visible: chart.at >= 0; x: chart.originX + chart.at * chart.step; width: 1; height: chart.plotHeight; color: Theme.lineStrong }
    Rectangle {
        visible: chart.at >= 0
        width: 9; height: 9; radius: 5; color: Theme.accent; border { width: 2; color: Theme.card }
        x: chart.originX + chart.at * chart.step - 4; y: chart.at >= 0 ? chart.yOf(chart.values[chart.at]) - 4 : 0
    }
    Rectangle {
        visible: chart.at >= 0
        x: Math.max(0, Math.min(chart.width - width, chart.originX + chart.at * chart.step - width / 2)); y: -14
        width: read.implicitWidth + 16; height: 22; radius: Theme.radiusSmall; color: Theme.raised; border.color: Theme.lineStrong
        AText { id: read; anchors.centerIn: parent; font.pixelSize: Theme.tiny; text: chart.at >= 0 ? chart.format(chart.values[chart.at]) : "" }
    }
}
