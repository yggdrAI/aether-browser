// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick
import Aether.UI

Text {
    color: Theme.text
    font.family: Theme.sans
    font.pixelSize: Theme.body
    elide: Text.ElideRight
    // Titles and names come from web pages: never read them as markup.
    textFormat: Text.PlainText
    verticalAlignment: Text.AlignVCenter
}
