// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 S1A and S2A. Typed operation families for the SVG geometry and container renderers, both engines: the
// layer-based (RenderSVG*) and the legacy (LegacyRenderSVG*) ones.
//
// The renderers (rendertree) keep their place in the box tree, the geometry they store (bounding boxes, the
// shape's path, transforms, viewports), their style changes, resource notifications and hit testing. What they
// used to execute inline is split by stage:
//
//  - SvgGeometryLayoutClient (boxlayout): the layout passes of containers, shapes, images, the foreignObject
//    box and the root element, the sizes they take from their viewport (replaced size, nested viewport,
//    foreignObject width and height) and the viewport bookkeeping of the legacy engine.
//  - SvgGeometryPaintClient (paint): painting containers, shapes, images, foreignObject and the root element,
//    drawing the fill, the stroke and the markers of the shapes, and clipping to a nested viewport.
//
// The forwarding members in the renderers' own files keep the original signatures (they are all vtable slots
// or called from another renderer); the integrated families call the private ...Implementation members, the
// original bodies, from the layout and paint translation units. An operation without its service stops with a
// capability assertion instead of a silent default (see SvgGeometryStageState.h).
//
// Members that only their own half calls (the image's buffered foreground, the shape's marker order, the
// root's content layout, ...) moved without a forwarder and are not in these families.

#include "RenderBox.h"
#include "RenderStageServices.h"

namespace WebCore {

class GraphicsContext;
struct PaintInfo;
class LegacyRenderSVGContainer;
class LegacyRenderSVGEllipse;
class LegacyRenderSVGForeignObject;
class LegacyRenderSVGHiddenContainer;
class LegacyRenderSVGImage;
class LegacyRenderSVGPath;
class LegacyRenderSVGRect;
class LegacyRenderSVGRoot;
class LegacyRenderSVGShape;
class LegacyRenderSVGViewportContainer;
class RenderSVGContainer;
class RenderSVGEllipse;
class RenderSVGForeignObject;
class RenderSVGHiddenContainer;
class RenderSVGImage;
class RenderSVGPath;
class RenderSVGRect;
class RenderSVGRoot;
class RenderSVGShape;
class RenderSVGViewportContainer;

class SvgGeometryLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layout(RenderSVGContainer& renderer) = 0;
    virtual void layoutChildren(RenderSVGContainer& renderer) = 0;

    virtual void updateLogicalWidth(RenderSVGForeignObject& renderer) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderSVGForeignObject& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual void layout(RenderSVGForeignObject& renderer) = 0;

    virtual void layout(RenderSVGHiddenContainer& renderer) = 0;

    virtual void layout(RenderSVGImage& renderer) = 0;
    virtual bool updateImageViewport(RenderSVGImage& renderer) = 0;

    virtual LayoutUnit computeReplacedLogicalWidth(const RenderSVGRoot& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) = 0;
    virtual LayoutUnit computeReplacedLogicalHeight(const RenderSVGRoot& renderer, std::optional<LayoutUnit> estimatedUsedWidth) = 0;
    virtual void layout(RenderSVGRoot& renderer) = 0;

    virtual void layout(RenderSVGShape& renderer) = 0;

    virtual bool updateLayoutSizeIfNeeded(RenderSVGViewportContainer& renderer) = 0;

    virtual void layout(LegacyRenderSVGContainer& renderer) = 0;

    virtual void updateLogicalWidth(LegacyRenderSVGForeignObject& renderer) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const LegacyRenderSVGForeignObject& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual void layout(LegacyRenderSVGForeignObject& renderer) = 0;

    virtual void layout(LegacyRenderSVGHiddenContainer& renderer) = 0;

    virtual void layout(LegacyRenderSVGImage& renderer) = 0;
    virtual bool updateImageViewport(LegacyRenderSVGImage& renderer) = 0;

    virtual LayoutUnit computeReplacedLogicalWidth(const LegacyRenderSVGRoot& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) = 0;
    virtual LayoutUnit computeReplacedLogicalHeight(const LegacyRenderSVGRoot& renderer, std::optional<LayoutUnit> estimatedUsedWidth) = 0;
    virtual void layout(LegacyRenderSVGRoot& renderer) = 0;

    virtual void layout(LegacyRenderSVGShape& renderer) = 0;

    virtual void determineIfLayoutSizeChanged(LegacyRenderSVGViewportContainer& renderer) = 0;
    virtual void calcViewport(LegacyRenderSVGViewportContainer& renderer) = 0;
};

class SvgGeometryPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // Sets the stroke of the element's style on a context: measuring a stroked path asks for it (Path::strokeBoundingRect).
    virtual void applyStrokeStyle(const RenderElement& renderer, GraphicsContext& context) = 0;

    virtual void paint(RenderSVGContainer& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void fillShape(const RenderSVGEllipse& renderer, GraphicsContext& context) = 0;
    virtual void strokeShape(const RenderSVGEllipse& renderer, GraphicsContext& context) = 0;

    virtual void paint(RenderSVGForeignObject& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void paint(RenderSVGImage& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void strokeShape(const RenderSVGPath& renderer, GraphicsContext& context) = 0;
    virtual void drawMarkers(RenderSVGPath& renderer, PaintInfo& paintInfo) = 0;

    virtual void fillShape(const RenderSVGRect& renderer, GraphicsContext& context) = 0;
    virtual void strokeShape(const RenderSVGRect& renderer, GraphicsContext& context) = 0;

    virtual void paint(RenderSVGRoot& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintObject(RenderSVGRoot& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void fillShape(const RenderSVGShape& renderer, GraphicsContext& context) = 0;
    virtual void strokeShape(const RenderSVGShape& renderer, GraphicsContext& context) = 0;
    virtual void paint(RenderSVGShape& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void paint(LegacyRenderSVGContainer& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void fillShape(const LegacyRenderSVGEllipse& renderer, GraphicsContext& context) = 0;
    virtual void strokeShape(const LegacyRenderSVGEllipse& renderer, GraphicsContext& context) = 0;

    virtual void paint(LegacyRenderSVGForeignObject& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void paint(LegacyRenderSVGImage& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void strokeShape(const LegacyRenderSVGPath& renderer, GraphicsContext& context) = 0;
    virtual void drawMarkers(LegacyRenderSVGPath& renderer, PaintInfo& paintInfo) = 0;

    virtual void fillShape(const LegacyRenderSVGRect& renderer, GraphicsContext& context) = 0;
    virtual void strokeShape(const LegacyRenderSVGRect& renderer, GraphicsContext& context) = 0;

    virtual void paintReplaced(LegacyRenderSVGRoot& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void fillShape(const LegacyRenderSVGShape& renderer, GraphicsContext& context) = 0;
    virtual void strokeShape(const LegacyRenderSVGShape& renderer, GraphicsContext& context) = 0;
    virtual void paint(LegacyRenderSVGShape& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    virtual void applyViewportClip(LegacyRenderSVGViewportContainer& renderer, PaintInfo& paintInfo) = 0;
    virtual void paint(LegacyRenderSVGViewportContainer& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installSvgGeometryLayoutFamily(RenderStageServices&);
void installSvgGeometryPaintFamily(RenderStageServices&);

} // namespace WebCore
