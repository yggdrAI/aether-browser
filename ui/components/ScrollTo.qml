// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// Brings an entry of a list into view without a jump.
NumberAnimation {
    id: glide
    required property ListView list
    target: list
    property: list.orientation === ListView.Horizontal ? "contentX" : "contentY"
    duration: Theme.slow; easing.type: Theme.ease
    function go(index) {
        stop();
        const before = list[property];
        list.positionViewAtIndex(index, ListView.Contain);
        const after = list[property];
        if (after === before || !Theme.moving || !Theme.settled) return;
        list[property] = before;
        from = before; to = after;
        start();
    }
}
