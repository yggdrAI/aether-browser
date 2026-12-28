// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QQuickItem>

// Rounds what lies below it by erasing the corners, down to the desktop behind
// a translucent window. A mask over a live web view would cost a pass per frame
// and went blank when Chromium replaced its surface; this only blends four
// small squares over it. Needs a real graphics API, not the software renderer.
class CornerCutter : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
public:
    explicit CornerCutter(QQuickItem *parent = nullptr) : QQuickItem(parent) { setFlag(ItemHasContents); }
    qreal radius() const { return m_radius; }
    void setRadius(qreal r);

Q_SIGNALS:
    void radiusChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &now, const QRectF &before) override;

private:
    qreal m_radius = 14;
};
