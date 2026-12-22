/*
 * Copyright (C) 2006 Apple Inc. All rights reserved.
 * Copyright (C) 2009 Google, Inc.
 * Copyright (C) 2020, 2021, 2022 Igalia S.L.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

#include "AffineTransform.h"
#include "FloatPoint.h"
#include "FloatRect.h"
#include "PaintPhase.h"
#include "RenderSVGBlock.h"
#include "SVGBoundingBoxComputation.h"

namespace WebCore {

class SVGForeignObjectElement;

class RenderSVGForeignObject final : public RenderSVGBlock {
    WTF_MAKE_TZONE_ALLOCATED(RenderSVGForeignObject);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(RenderSVGForeignObject);
public:
    RenderSVGForeignObject(SVGForeignObjectElement&, Style::ComputedStyle&&);
    virtual ~RenderSVGForeignObject();

    SVGForeignObjectElement& NODELETE foreignObjectElement() const;

    void paint(PaintInfo&, const LayoutPoint&) override;

    void layout() override;

    FloatRect objectBoundingBox() const final { return m_viewport; }
    FloatRect strokeBoundingBox() const final { return m_viewport; }
    FloatRect repaintRectInLocalCoordinates(RepaintRectCalculation = RepaintRectCalculation::Fast) const final { return SVGBoundingBoxComputation::computeRepaintBoundingBox(*this); }
    FloatRect decoratedBoundingBox() const final { return m_viewport; }

    bool isObjectBoundingBoxValid() const { return !m_viewport.isEmpty(); }
    bool objectBoundingBoxIsEmpty() const final { return !isObjectBoundingBoxValid(); }

private:
    void graphicsElement() const = delete;
    ASCIILiteral renderName() const override { return "RenderSVGForeignObject"_s; }

    void updateLogicalWidth() override;
    LogicalExtentComputedValues computeLogicalHeight(LayoutUnit logicalHeight, LayoutUnit logicalTop) const override;

    LayoutRect overflowClipRect(const LayoutPoint& location, OverlayScrollbarSizeRelevancy = OverlayScrollbarSizeRelevancy::IgnoreOverlayScrollbarSize, PaintPhase = PaintPhase::BlockBackground) const final;

    void updateFromStyle() final;

    // Enforce <fO> to carry a transform: <fO> should behave as absolutely positioned container
    // for CSS content. Thus it needs to become a rootPaintingLayer during paint() such that
    // fixed position content uses the <fO> as ancestor layer (when computing offsets from the container).
    bool needsHasSVGTransformFlags() const final { return true; }

    void applyTransform(TransformationMatrix&, const Style::ComputedStyle&, const FloatRect& boundingBox, OptionSet<Style::TransformResolverOption>) const final;

    FloatRect m_viewport;

    // G5 S1A and S2A. The original bodies of the layout and paint members above. RenderSVGForeignObject runs them through the typed
    // families of rendering/stage/svg-geo/SvgGeometryStageClients.h: the members above keep their signatures and forward to
    // the family, and the family calls these, which are defined in layout/algorithms/g5/svg-geo/RenderSVGForeignObjectLayout.cpp and paint/g5/svg-geo/RenderSVGForeignObjectPaint.cpp.
    friend class IntegratedSvgGeometryLayout;
    friend class IntegratedSvgGeometryPaint;
    void paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset);
    void updateLogicalWidthImplementation();
    RenderBox::LogicalExtentComputedValues computeLogicalHeightImplementation(LayoutUnit, LayoutUnit logicalTop) const;
    void layoutImplementation();
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_RENDER_OBJECT(RenderSVGForeignObject, isRenderSVGForeignObject())
