// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtWebEngine
import QtQuick.Effects
import Aether.UI

Item {
    id: bar
    required property var win
    readonly property var view: win.currentTab?.view ?? null
    property int matches: 0
    property int active: 0
    property bool open_: false
    width: 380; height: 46
    visible: open_ || opacity > 0; opacity: open_ ? 1 : 0
    transform: Translate { y: bar.open_ ? 0 : -14 * Theme.travel; Behavior on y { NumberAnimation { duration: Theme.normal; easing.type: Theme.pop; easing.overshoot: Theme.bounce } } }
    Behavior on opacity { NumberAnimation { duration: Theme.fast } }
    function open() { if (!view) return; open_ = true; field.forceActiveFocus(); field.selectAll(); find(0); }
    function close() { if (!open_) return; open_ = false; view?.findText(""); win.focusPage(); }
    function find(flags) { if (view && open_) view.findText(field.text, flags); if (!field.text) matches = 0; }
    onViewChanged: open_ = false
    Connections {
        target: bar.view
        function onFindTextFinished(result) { bar.matches = result.numberOfMatches; bar.active = result.activeMatch; }
    }
    RectangularShadow { anchors.fill: bg; radius: bg.radius; blur: 24; offset.y: 6; color: Theme.shadow }
    Rectangle { id: bg; anchors.fill: parent; radius: Theme.radius + 2; color: Theme.raised; border.color: Theme.lineStrong }
    Row {
        x: 7; anchors.verticalCenter: parent.verticalCenter; spacing: 4
        AField {
            id: field
            width: 210; height: 32; iconName: "search"; placeholderText: qsTr("Find in page")
            failed: text !== "" && bar.matches === 0
            onTextEdited: bar.find(0)
            Keys.onReturnPressed: event => bar.find(event.modifiers & Qt.ShiftModifier ? WebEngineView.FindBackward : 0)
            Keys.onEscapePressed: bar.close()
        }
        AText { width: 56; height: 32; horizontalAlignment: Text.AlignHCenter; color: Theme.textFaint; font.pixelSize: Theme.small; text: field.text ? qsTr("%1 of %2").arg(bar.active).arg(bar.matches) : "" }
        IconButton { iconName: "chevron-up"; tip: qsTr("Previous"); width: 28; onClicked: bar.find(WebEngineView.FindBackward) }
        IconButton { iconName: "chevron-down"; tip: qsTr("Next"); width: 28; onClicked: bar.find(0) }
        IconButton { iconName: "x"; tip: qsTr("Close"); width: 28; onClicked: bar.close() }
    }
}
