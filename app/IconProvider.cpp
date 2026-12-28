// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "IconProvider.h"

#include <QFile>
#include <QPainter>
#include <QSvgRenderer>

using namespace Qt::StringLiterals;

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requested)
{
    QFile f(u":/icons/"_s + id.section(u'/', 0, 0) + u".svg");
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("no icon named %s", qPrintable(id));
        return {};
    }
    const QColor color(u'#' + id.section(u'/', 1, 1)); // aarrggbb or rrggbb
    QByteArray svg = f.readAll();
    svg.replace("currentColor", color.name(QColor::HexRgb).toLatin1());
    const QSize s = requested.isValid() && !requested.isEmpty() ? requested : QSize(24, 24);
    QImage image(s, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setOpacity(color.alphaF());
    QSvgRenderer(svg).render(&p);
    if (size)
        *size = s;
    return image;
}
