// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Aether.Core
import Aether.UI

SettingsSection {
    id: section
    component Choice: ASettingRow { id: row; property string pref; property var options; ASelect { implicitWidth: 190; value: Prefs[row.pref]; options: row.options; onPicked: v => Prefs.set(row.pref, v) } }
    ACard {
        width: parent.width; title: qsTr("Smoother long pages"); note: qsTr("Changes on this page apply when a site is loaded again.")
        SwitchRow { label: qsTr("Skip what is not on screen"); note: qsTr("On YouTube, X, ChatGPT, Claude and Gemini. Comments and long conversations are laid out only when you reach them, and effects that redraw all the time are left out."); pref: "siteFast" }
    }
    ACard {
        width: parent.width; title: qsTr("YouTube")
        Choice { label: qsTr("Preferred quality"); note: qsTr("The next lower one if a video does not have it."); pref: "ytQuality"; options: [{ value: "auto", label: qsTr("YouTube decides") }, { value: "highres", label: "8K" }, { value: "hd2160", label: "4K" }, { value: "hd1440", label: "1440p" }, { value: "hd1080", label: "1080p" }, { value: "hd720", label: "720p" }, { value: "large", label: "480p" }] }
        Choice { label: qsTr("Preferred speed"); pref: "ytSpeed"; options: [0.75, 1.0, 1.25, 1.5, 1.75, 2.0].map(s => ({ value: s, label: s + " ×" })) }
        SwitchRow { label: qsTr("Open videos in theatre mode"); pref: "ytTheatre" }
        SwitchRow { label: qsTr("Play the next video by itself"); pref: "ytNext" }
        SwitchRow { label: qsTr("Ask whether I am still watching"); pref: "ytAsks" }
        SwitchRow { label: qsTr("Show Shorts"); pref: "ytShorts" }
        SwitchRow { label: qsTr("Show suggestions on the start page"); pref: "ytHome" }
        SwitchRow { label: qsTr("Show suggestions beside the video"); note: qsTr("Without them and in theatre mode, little more than the video is left."); pref: "ytRelated" }
        SwitchRow { label: qsTr("Show suggestions over the video"); pref: "ytEndCards" }
        SwitchRow { label: qsTr("Show comments"); pref: "ytComments" }
    }
    ACard {
        width: parent.width; title: qsTr("X (Twitter)")
        SwitchRow { label: qsTr("Open with the accounts I follow"); note: qsTr("Instead of the posts X chooses."); pref: "xFollowing" }
        SwitchRow { label: qsTr("Wide timeline"); note: qsTr("Hides the column on the right."); pref: "xWide" }
        SwitchRow { label: qsTr("Show trends and suggested accounts"); pref: "xTrends" }
        SwitchRow { label: qsTr("Show offers for Premium and Grok"); pref: "xPromos" }
        SwitchRow { label: qsTr("Show the numbers of likes and views"); pref: "xCounts" }
    }
    ACard {
        width: parent.width; title: qsTr("ChatGPT, Claude and Gemini")
        SwitchRow { label: qsTr("Wide conversations"); note: qsTr("Uses the width of the window for text, code and tables."); pref: "chatWide" }
    }
    ACard {
        width: parent.width; title: qsTr("Any site")
        ASettingRow { label: qsTr("Media controls"); note: qsTr("Speed, louder than 100 %, even loudness, picture settings and repeating a part, for any video.  %1").arg(Shortcuts.sequence("media")); AButton { text: qsTr("Open"); iconName: "music"; onClicked: section.win.commands.media() } }
        SwitchRow { label: qsTr("Videos wait for a click"); pref: "blockAutoplay" }
    }
}
