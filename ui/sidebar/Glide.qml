// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

// The list puts its rows where they belong at once; this lets the drawing follow. So the places
// are right at any moment, also while the rows change their size.
Translate {
    id: glide
    required property Item item          // what is placed
    property bool across: false          // a row instead of a column
    property bool jumps: false           // rows went or changed places just now
    property real was: NaN
    property real lag: 0
    readonly property real at: across ? item.x : item.y
    x: across ? lag : 0; y: across ? 0 : lag
    onAtChanged: {
        if (jumps && was === was && Theme.moving && Theme.settled) { lag += was - at; slide.restart(); }
        was = at;
    }
    Component.onCompleted: Qt.callLater(() => { if (glide) glide.was = glide.at; })
    readonly property NumberAnimation slide: NumberAnimation { target: glide; property: "lag"; to: 0; duration: Theme.normal; easing.type: Theme.ease }
}
