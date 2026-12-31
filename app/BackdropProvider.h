// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QQuickImageProvider>

// A picture blurred once and for good: "image://blurred/<0-100>/<encoded file>", with "?n" for a new version. It is made small,
// because the graphics card smooths it when it is drawn large, so glass over it costs nothing.
class BackdropProvider : public QQuickImageProvider
{
public:
    BackdropProvider() : QQuickImageProvider(Image, ForceAsynchronousImageLoading) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override;
};
