// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

// Title of a tab group; folds and unfolds it.
AbstractButton {
    id: head
    required property string section
    required property var win
    property bool strip: false
    property bool compact: false
    readonly property bool folded: win.isFolded(section)
    readonly property color tint: Theme.hostColor(section)
    readonly property bool named: section !== "" // the view shows a head for tabs without a group, too
    enabled: named
    transform: Glide { id: glide; item: head; across: head.strip; jumps: head.ListView.view?.jumps ?? false }
    onSectionChanged: glide.was = NaN // the view uses it for another group
    width: !named && strip ? 0 : strip ? Math.min(160, label.implicitWidth + 34) : ListView.view?.width ?? 0
    height: !named ? 0 : strip ? 34 : 28
    hoverEnabled: true
    Accessible.name: folded ? qsTr("Unfold group %1").arg(section) : qsTr("Fold group %1").arg(section)
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onClicked: win.tabs.foldGroup(section, !folded)
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => head.win.showGroupMenu(head, head.section, p.position) }
    background: Rectangle { visible: head.named; anchors { fill: parent; margins: 2 } radius: Theme.radiusSmall; color: head.strip ? Qt.alpha(head.tint, head.hovered ? 0.55 : 0.38) : head.hovered ? Theme.hover : "transparent"; AFocusRing { target: head } }
    contentItem: Item {
        visible: head.named
        Rectangle { x: head.compact ? (parent.width - width) / 2 : 6; width: 9; height: 9; radius: 5; color: head.tint; anchors.verticalCenter: parent.verticalCenter }
        AText { id: label; visible: !head.compact; x: 22; width: parent.width - x - (head.strip ? 4 : 24); height: parent.height; text: head.section; font.pixelSize: Theme.small; font.weight: Font.DemiBold; color: head.strip ? Theme.text : Theme.textMuted }
        AIcon { visible: !head.compact && !head.strip; name: "chevron-down"; rotation: head.folded ? -90 : 0; Behavior on rotation { NumberAnimation { duration: Theme.normal; easing.type: Theme.ease } } size: 13; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } }
    }
}
