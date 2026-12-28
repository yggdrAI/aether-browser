// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "CornerCutter.h"

#include <QSGGeometryNode>
#include <QSGMaterial>

#include <array>
#include <cstring>

namespace {
struct Shader : QSGMaterialShader {
    Shader()
    {
        setShaderFileName(VertexStage, QStringLiteral(":/shaders/corner.vert.qsb"));
        setShaderFileName(FragmentStage, QStringLiteral(":/shaders/corner.frag.qsb"));
        setFlag(UpdatesGraphicsPipelineState);
    }
    bool updateUniformData(RenderState &state, QSGMaterial *, QSGMaterial *) override
    {
        if (!state.isMatrixDirty())
            return false;
        const QMatrix4x4 m = state.combinedMatrix();
        std::memcpy(state.uniformData()->data(), m.constData(), 64);
        return true;
    }
    bool updateGraphicsPipelineState(RenderState &, GraphicsPipelineState *ps, QSGMaterial *, QSGMaterial *) override
    {
        ps->blendEnable = true;
        ps->separateBlendFactors = false;
        ps->srcColor = GraphicsPipelineState::Zero;
        ps->dstColor = GraphicsPipelineState::OneMinusSrcAlpha;
        return true;
    }
};

struct Eraser : QSGMaterial {
    Eraser() { setFlag(Blending); }
    QSGMaterialType *type() const override { static QSGMaterialType t; return &t; }
    QSGMaterialShader *createShader(QSGRendererInterface::RenderMode) const override { return new Shader; }
};
}

void CornerCutter::setRadius(qreal r)
{
    if (qFuzzyCompare(r, m_radius))
        return;
    m_radius = r;
    update();
    Q_EMIT radiusChanged();
}

void CornerCutter::geometryChange(const QRectF &now, const QRectF &before)
{
    QQuickItem::geometryChange(now, before);
    update();
}

QSGNode *CornerCutter::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    const float r = float(m_radius), w = float(width()), h = float(height());
    if (r <= 0 || w < 2 * r || h < 2 * r) {
        delete old;
        return nullptr;
    }
    auto *node = static_cast<QSGGeometryNode *>(old);
    if (!node) {
        node = new QSGGeometryNode;
        auto *g = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 24);
        g->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(g);
        node->setMaterial(new Eraser);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }
    // Each corner is a square; the second pair says how far a point is from the
    // centre of its circle, with the radius as one.
    auto *v = node->geometry()->vertexDataAsTexturedPoint2D();
    for (const auto &[x, y, u, t] : {std::array{0.f, 0.f, -1.f, -1.f}, {w - r, 0.f, 0.f, -1.f}, {0.f, h - r, -1.f, 0.f}, {w - r, h - r, 0.f, 0.f}}) {
        const auto put = [&](float dx, float dy) { (v++)->set(x + dx * r, y + dy * r, u + dx, t + dy); };
        put(0, 0), put(1, 0), put(0, 1), put(1, 0), put(1, 1), put(0, 1);
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}
