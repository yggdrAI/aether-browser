// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import Aether.Core
import Aether.UI

// Choice of the background of new tabs, as small pictures of it.
Column {
    id: pick
    spacing: 10
    Flow {
        width: parent.width; spacing: 10
        Repeater {
            model: [{ id: "horizon", name: qsTr("Horizon") }, { id: "dawn", name: qsTr("Dawn") }, { id: "aurora", name: qsTr("Aurora") }, { id: "peaks", name: qsTr("Peaks") }, { id: "picture", name: qsTr("Own picture") }, { id: "glass", name: qsTr("Glass") }, { id: "plain", name: qsTr("Plain") }]
            AbstractButton {
                id: choice
                required property var modelData
                readonly property bool on: Prefs.scene === modelData.id
                width: Math.floor((parent.width + 10) / 3) - 10; height: width * 0.56 + 26; hoverEnabled: true
                Accessible.role: Accessible.RadioButton; Accessible.name: modelData.name; Accessible.checked: on
                HoverHandler { cursorShape: Qt.PointingHandCursor }
                onClicked: if (modelData.id === "picture" && (on || !Prefs.wallpaper)) file.open(); else Prefs.set("scene", modelData.id)
                background: null
                contentItem: Item {
                    Item {
                        width: parent.width; height: parent.height - 26; clip: true
                        Rectangle { anchors.fill: parent; color: Theme.page }
                        Scene { anchors.fill: parent; kind: choice.modelData.id }
                        Image { anchors.fill: parent; visible: choice.modelData.id === "glass"; source: visible ? Theme.backdropSource : ""; fillMode: Image.PreserveAspectCrop; asynchronous: true }
                        AIcon { visible: choice.modelData.id === "picture" && !Prefs.wallpaper; anchors.centerIn: parent; name: "image"; size: 20 }
                    }
                    PageCorners { width: parent.width; height: parent.height - 26; radius: Theme.radius; color: Theme.card }
                    Rectangle { width: parent.width; height: parent.height - 26; radius: Theme.radius; color: "transparent"; border { width: choice.on ? 2 : 1; color: choice.on ? Theme.accent : choice.hovered ? Theme.lineStrong : Theme.line } }
                    AText { x: 3; anchors.bottom: parent.bottom; width: parent.width - 6; height: 22; text: choice.modelData.name; font.pixelSize: Theme.small; color: choice.on ? Theme.text : Theme.textMuted }
                }
                AFocusRing { target: choice }
            }
        }
    }
    ASettingRow { visible: Prefs.scene === "picture"; label: qsTr("Picture"); AButton { text: qsTr("Choose"); iconName: "image"; onClicked: file.open() } }
    ASettingRow { visible: Prefs.scene === "picture"; label: qsTr("Dim the picture"); ASlider { implicitWidth: 140; from: 0; to: 0.8; value: Prefs.wallpaperDim; Accessible.name: qsTr("Dim the picture"); onMoved: Prefs.set("wallpaperDim", value) } }
    FileDialog { id: file; nameFilters: [qsTr("Pictures (*.jpg *.jpeg *.png *.webp *.avif)")]; onAccepted: { Prefs.set("wallpaper", App.localPath(selectedFile)); Prefs.set("scene", "picture"); } }
}
