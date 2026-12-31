// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// The space kept free for something that slides. A web page is laid out anew at each
// change of its size, so it changes once: before the thing comes, or after it has gone.
Item {
    id: room
    property real wish: 0
    property bool direct: false          // the user drags the edge
    property real size: 0
    onWishChanged: fit()
    Component.onCompleted: { wait.stop(); size = wish; }
    function fit() {
        if (direct || wish >= size || !Theme.moving || !Theme.settled) { wait.stop(); size = wish; }
        else wait.restart();
    }
    Timer { id: wait; interval: Theme.normal; onTriggered: room.size = room.wish }
}
