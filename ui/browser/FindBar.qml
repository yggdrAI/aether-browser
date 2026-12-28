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
    visible: false
    width: 380; height: 46
    function open() { if (!view) return; visible = true; field.forceActiveFocus(); field.selectAll(); find(0); }
    function close() { if (!visible) return; visible = false; view?.findText(""); win.focusPage(); }
    function find(flags) { if (view && visible) view.findText(field.text, flags); if (!field.text) matches = 0; }
    onViewChanged: visible = false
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
