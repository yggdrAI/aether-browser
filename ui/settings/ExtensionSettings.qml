// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtWebEngine
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    readonly property string profileName: win?.profileName ?? "default"
    readonly property var manager: Profiles.get(profileName)?.extensionManager ?? null
    property int revision: 0
    property var installed: []
    // Not those built into the engine. The engine does not tell when the list changes, so it is read again.
    function list() { installed = (manager?.extensions ?? []).filter(e => e.isInstalled); }
    onRevisionChanged: list()
    onManagerChanged: list()
    function install(file) {
        const source = App.extensionSource(file);
        if (!source) { win.toast(qsTr("That is not an extension AETHER can read"), "warning"); return; }
        confirm.source = source; confirm.open();
    }
    ACard {
        width: parent.width; title: qsTr("Extensions"); note: qsTr("For the profile “%1”. The engine supports only a part of what extensions can do in Chrome: page scripts and pop-ups mostly work, many others do not. There is no store and no automatic update.").arg(section.profileName)
        Repeater {
            model: section.installed
            ASettingRow {
                id: row
                required property var modelData
                label: modelData.name; note: modelData.error || modelData.description
                Row {
                    spacing: 6
                    IconButton { visible: String(row.modelData.actionPopupUrl) !== "" && row.modelData.isEnabled; iconName: "external-link"; tip: qsTr("Open its window"); onClicked: section.win.openTab(row.modelData.actionPopupUrl) }
                    ASwitch { anchors.verticalCenter: parent.verticalCenter; on: row.modelData.isEnabled; Accessible.name: row.label; onFlipped: on => { section.manager.setExtensionEnabled(row.modelData, on); ++section.revision; } }
                    IconButton { visible: row.modelData.isInstalled; iconName: "trash-2"; tip: qsTr("Remove"); onClicked: section.manager.uninstallExtension(row.modelData) }
                }
            }
        }
        Row {
            spacing: Theme.gap2
            AButton { text: qsTr("Add from a file"); iconName: "puzzle"; onClicked: file.open() }
            AButton { text: qsTr("Add from a folder"); iconName: "folder"; onClicked: folder.open() }
        }
    }
    FileDialog { id: file; nameFilters: [qsTr("Extensions (*.crx *.zip)")]; onAccepted: section.install(selectedFile) }
    FolderDialog { id: folder; onAccepted: section.install(selectedFolder) }
    ADialog { id: confirm; property string source; title: qsTr("Add this extension?"); message: qsTr("An extension can read and change the pages you visit. Add only what comes from someone you trust."); confirmText: qsTr("Add"); danger: true; onConfirmed: section.manager.installExtension(source) }
    Connections {
        target: section.manager
        function onInstallFinished(e) {
            ++section.revision;
            if (e.error) section.win.toast(qsTr("The extension was not added: %1").arg(e.error), "warning");
            else { section.manager.setExtensionEnabled(e, true); section.win.toast(qsTr("%1 added").arg(e.name), "good"); }
        }
        function onUninstallFinished(e) { ++section.revision; if (e.error) section.win.toast(e.error, "warning"); }
    }
}
