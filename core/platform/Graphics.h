// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QString>
#include <QUrl>

// Which graphics drivers the browser loads.
//
// On laptops with two graphics cards the EGL and Vulkan loaders open every
// driver they find. Opening NVIDIA's keeps that card awake although all
// drawing happens on the other one. If no screen is connected to it, its
// driver is left out; the user's own driver variables always win.
namespace Graphics {
// True if a screen is connected to another card and none to an NVIDIA card.
bool nvidiaIsIdle(const QString &drmDir = QStringLiteral("/sys/class/drm"));
// Call before anything graphical starts.
void leaveIdleCardAsleep();
// Opens a file or address in another program, without our driver choice.
void openExternally(const QUrl &url);
}
