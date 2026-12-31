// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "BackdropProvider.h"

#include <QImageReader>
#include <QUrl>

#include <vector>

namespace {
// Three box blurs come close to a Gaussian one.
void smooth(QImage &image, int radius)
{
    const int w = image.width(), h = image.height();
    std::vector<QRgb> line(size_t(std::max(w, h)));
    const auto pass = [&](QRgb *start, int step, int n) {
        for (int i = 0; i < n; ++i)
            line[size_t(i)] = start[i * step];
        int r = 0, g = 0, b = 0;
        const auto at = [&](int i) { return line[size_t(std::clamp(i, 0, n - 1))]; };
        const auto add = [&](QRgb c, int sign) { r += sign * qRed(c); g += sign * qGreen(c); b += sign * qBlue(c); };
        for (int i = -radius; i <= radius; ++i)
            add(at(i), 1);
        const int all = 2 * radius + 1;
        for (int i = 0; i < n; ++i) {
            start[i * step] = qRgb(r / all, g / all, b / all);
            add(at(i + radius + 1), 1);
            add(at(i - radius), -1);
        }
    };
    auto *bits = reinterpret_cast<QRgb *>(image.bits());
    const int stride = int(image.bytesPerLine() / 4);
    for (int round = 0; round < 3; ++round) {
        for (int y = 0; y < h; ++y)
            pass(bits + y * stride, 1, w);
        for (int x = 0; x < w; ++x)
            pass(bits + x, stride, h);
    }
}
}

QImage BackdropProvider::requestImage(const QString &id, QSize *size, const QSize &)
{
    const int strength = std::clamp(id.section(u'/', 0, 0).toInt(), 0, 100);
    QImageReader reader(QUrl::fromPercentEncoding(id.section(u'/', 1).section(u'?', 0, 0).toUtf8()));
    reader.setAutoTransform(true);
    const int width = strength == 0 ? 2560 : strength < 25 ? 960 : 420;
    if (const QSize s = reader.size(); s.isValid() && s.width() > width)
        reader.setScaledSize(s.scaled(width, width, Qt::KeepAspectRatioByExpanding));
    QImage image = reader.read().convertToFormat(QImage::Format_RGB32);
    if (!image.isNull() && strength > 0)
        smooth(image, std::max(1, strength * image.width() / 100 / 14));
    if (size)
        *size = image.size();
    return image;
}
