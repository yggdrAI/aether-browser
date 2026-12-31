// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Lets an item arrive: it fades in and comes the last few pixels. Call play().
// The item must not bind its opacity to something else.
SequentialAnimation {
    id: enter
    required property Item item
    property real rise: 10               // from below; negative from above
    property real slide: 0               // from the right
    readonly property Translate shift: Translate {}
    Component.onCompleted: item.transform = [shift]
    function play() {
        if (!Theme.settled) return;      // what is there at the start does not arrive
        stop();
        item.opacity = 0; shift.y = rise * Theme.travel; shift.x = slide * Theme.travel;
        start();
    }
    ParallelAnimation {
        NumberAnimation { target: enter.item; property: "opacity"; to: 1; duration: Theme.normal; easing.type: Easing.OutCubic }
        NumberAnimation { target: enter.shift; properties: "x,y"; to: 0; duration: Theme.slow; easing.type: Theme.pop; easing.overshoot: Theme.bounce }
    }
}
