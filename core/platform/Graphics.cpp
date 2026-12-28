// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "platform/Graphics.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>

using namespace Qt::StringLiterals;

namespace {
const char *const kUserChoices[] = {"__EGL_VENDOR_LIBRARY_FILENAMES", "__EGL_VENDOR_LIBRARY_DIRS", "__GLX_VENDOR_LIBRARY_NAME",
                                    "__NV_PRIME_RENDER_OFFLOAD", "VK_DRIVER_FILES", "VK_ICD_FILENAMES", "VK_LOADER_DRIVERS_DISABLE",
                                    "VK_LOADER_DRIVERS_SELECT", "DRI_PRIME", "GBM_BACKEND"};
const QString kMesa = u"/usr/share/glvnd/egl_vendor.d/50_mesa.json"_s;
bool s_restricted = false;
}

bool Graphics::nvidiaIsIdle(const QString &drmDir)
{
    bool nvidiaPresent = false, otherScreen = false;
    const QDir drm(drmDir);
    for (const QString &card : drm.entryList({u"card*"_s}, QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (card.contains(u'-'))
            continue;
        const QString driver = QFileInfo(QFileInfo(drm.filePath(card + u"/device/driver")).canonicalFilePath()).fileName();
        const bool nvidia = driver.startsWith(u"nvidia") || driver == u"nouveau";
        nvidiaPresent |= nvidia;
        for (const QString &port : drm.entryList({card + u"-*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
            QFile status(drm.filePath(port + u"/status"));
            if (!status.open(QIODevice::ReadOnly) || status.readAll().trimmed() != "connected")
                continue;
            if (nvidia)
                return false;
            otherScreen = true;
        }
    }
    return nvidiaPresent && otherScreen;
}

void Graphics::leaveIdleCardAsleep()
{
    for (const char *name : kUserChoices)
        if (qEnvironmentVariableIsSet(name))
            return;
    if (!QFile::exists(kMesa) || !nvidiaIsIdle())
        return;
    qputenv("__EGL_VENDOR_LIBRARY_FILENAMES", kMesa.toLocal8Bit());
    qputenv("VK_LOADER_DRIVERS_DISABLE", "*nvidia*");
    s_restricted = true;
}

void Graphics::openExternally(const QUrl &url)
{
    if (!s_restricted) {
        QDesktopServices::openUrl(url);
        return;
    }
    // A game started from a link must be free to use the other card.
    QProcess opener;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove(u"__EGL_VENDOR_LIBRARY_FILENAMES"_s);
    env.remove(u"VK_LOADER_DRIVERS_DISABLE"_s);
    opener.setProcessEnvironment(env);
    opener.setProgram(u"xdg-open"_s);
    opener.setArguments({url.toString(QUrl::FullyEncoded)});
    if (!opener.startDetached())
        QDesktopServices::openUrl(url);
}
