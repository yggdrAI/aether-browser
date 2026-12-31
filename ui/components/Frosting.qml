// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

import QtQuick

// A small copy of an item for glass to look through. It is drawn again only when
// the item changes, or only on `scheduleUpdate()` when it is not live.
ShaderEffectSource {
    visible: false
    width: 1; height: 1
    mipmap: true; smooth: true
    textureSize: Qt.size(Math.max(1, Math.ceil((sourceItem?.width ?? 1) / 3)), Math.max(1, Math.ceil((sourceItem?.height ?? 1) / 3)))
}
