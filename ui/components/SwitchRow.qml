// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI
import Aether.Core

// A yes/no preference by name.
ASettingRow {
    id: row
    required property string pref
    ASwitch { on: Prefs[row.pref]; onFlipped: on => Prefs.set(row.pref, on); Accessible.name: row.label }
}
