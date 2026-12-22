// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 E. Typed operation families for the replaced-content renderers (RenderReplaced, RenderImage, RenderWidget, RenderReplica).
//
// The replaced-content renderers (rendertree) keep the tree, the intrinsic size they were given, the image resource
// and error state, the widget and its geometry, selection and highlight state, repaint rects, hit testing and
// the style reactions. What they used to execute inline is split by stage:
//
//  - RenderReplacedLayoutClient (boxlayout): the layout of a replaced box and the sizing that goes with it
//    (replaced width and height, aspect ratio, intrinsic widths and their contributions, the shadow
//    content of a media element) and the placement of a text track cue.
//  - RenderReplacedPaintClient (paint): the painting of replaced content, an image (its content, missing
//    image state and the opacity facts a painted image gives), a widget and a replica.
//
// One family serves all the renderers: an operation is overloaded on the renderer it runs on. The forwarding members in
// the rendering/ files keep the original signatures (vtable slots and every caller outside the halves); the integrated
// families call the private ...Implementation members, the original bodies, in layout/algorithms/g5/e/ and
// paint/g5/e/. An operation without its service stops with a capability assertion instead of a silent default.

#include "RenderStageServices.h"
#include "RenderImage.h"
#include "RenderReplaced.h"
#include "RenderReplica.h"
#include "RenderViewTransitionCapture.h"
#include "RenderWidget.h"
#include <wtf/OptionSet.h>

namespace WebCore {

struct PaintInfo;

class RenderReplacedLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderReplaced.
    virtual void layout(RenderReplaced& renderer) = 0;
    virtual std::optional<double> preferredAspectRatio(const RenderReplaced& renderer) = 0;
    virtual FloatSize preferredAspectRatioAsSize(const RenderReplaced& renderer) = 0;
    virtual LayoutUnit computeReplacedLogicalWidth(const RenderReplaced& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) = 0;
    virtual LayoutUnit computeReplacedLogicalHeight(const RenderReplaced& renderer, std::optional<LayoutUnit> estimatedUsedWidth) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderReplaced& renderer) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicKeywordLogicalWidths(const RenderReplaced& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderReplaced& renderer) = 0;
    virtual void layoutShadowContent(RenderReplaced& renderer, const LayoutSize& oldSize) = 0;

    // RenderImage.
    virtual LayoutUnit computeReplacedLogicalWidth(const RenderImage& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) = 0;
    virtual LayoutUnit computeReplacedLogicalHeight(const RenderImage& renderer, std::optional<LayoutUnit> estimatedUsedWidth) = 0;
    virtual void layout(RenderImage& renderer) = 0;
    virtual FloatSize preferredAspectRatioAsSize(const RenderImage& renderer) = 0;

    // RenderWidget.
    virtual void layout(RenderWidget& renderer) = 0;
    virtual FloatSize preferredAspectRatioAsSize(const RenderWidget& renderer) = 0;

    // RenderReplica.
    virtual void layout(RenderReplica& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderReplica& renderer) = 0;
};

class RenderReplacedPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderReplaced.
    virtual void paint(RenderReplaced& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    // RenderImage.
    virtual void paintReplaced(RenderImage& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paint(RenderImage& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual bool foregroundIsKnownToBeOpaqueInRect(const RenderImage& renderer, const LayoutRect& localRect, unsigned maxDepthToTest) = 0;
    virtual bool computeBackgroundIsKnownToBeObscured(RenderImage& renderer, const LayoutPoint& paintOffset) = 0;

    // RenderViewTransitionCapture.
    virtual void paintReplaced(RenderViewTransitionCapture& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    // RenderWidget.
    virtual void paint(RenderWidget& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;

    // RenderReplica.
    virtual void paint(RenderReplica& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderReplacedLayoutFamily(RenderStageServices&);
void installRenderReplacedPaintFamily(RenderStageServices&);

} // namespace WebCore
