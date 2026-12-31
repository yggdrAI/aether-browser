// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick

// Repeats over a list that is made anew at each update, but keeps the items:
// only what changed is drawn again, and what is under the pointer stays there.
// Delegates take their entry with `theId.at(index)`.
Repeater {
    id: rep
    property var rows: []
    property var kept: []
    property string seen
    model: ListModel {} // only its length counts; a plain number would build all anew when it changes
    onRowsChanged: sync()
    Component.onCompleted: sync()
    function at(i) { return kept[Math.max(0, i)]; } // a row that is being removed has the index -1
    function sync() {
        const list = Array.from(rows ?? []), n = list.length, now = JSON.stringify(list);
        if (now === seen) return;
        seen = now;
        kept = list.concat(kept.slice(n)); // items about to go still read their old entry
        while (model.count < n) model.append({ used: true });
        if (model.count > n) model.remove(n, model.count - n);
    }
}
