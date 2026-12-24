// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B1. Typed operation families for RenderBox.
//
// RenderBox (rendertree) keeps the stored box geometry (border box, margins,
// overflow, overriding sizes, grid-area sizes), the flag queries and the pure
// geometry/tree operations. What it used to execute inline is split by stage:
//
//  - RenderBoxLayoutClient (boxlayout): the box layout driver, the width and
//    height computations, preferred-width contributions, margin resolution,
//    positioned layout, overflow propagation from children, float and
//    percentage-height bookkeeping, shape-outside and the layout half of the
//    style-change notifications.
//  - RenderBoxPaintClient (paint/compositing): background and mask drawing,
//    the opacity/obscuration queries that read paint state, image-change
//    repaints and the compositor notifications of the root and body boxes.
//
// The lower forwarding entries keep the original RenderBox signatures; the
// implementations call the private ...Implementation members (the original
// bodies, unchanged) from the upper translation units. A renderer without a
// service for a family has no way to execute that family's operations, and
// says so with a capability assertion instead of a silent no-op.

#include "RenderBox.h"
#include "RenderStageServices.h"
#include <wtf/OptionSet.h>

namespace WebCore {

class Element;
class RenderFragmentContainer;
struct PaintInfo;

namespace Style {
class Image;
}

class RenderBoxLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderBox::layout(): lay out the children that need it, then clear this renderer's flag.
    virtual void layout(RenderBox&) = 0;
    virtual void updateLogicalWidth(RenderBox&) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderBox&, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual LayoutUnit availableLogicalHeight(const RenderBox&, AvailableLogicalHeightType) = 0;
    virtual PositionWithAffinity positionForPoint(RenderBox&, const LayoutPoint&, HitTestSource, const RenderFragmentContainer*) = 0;
    virtual void addOverflowFromInFlowChildren(RenderBox&, OptionSet<RenderBox::ComputeOverflowOptions>) = 0;
    virtual bool shouldResetLogicalHeightBeforeLayout(const RenderBox&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderBox&) = 0;
    virtual LayoutUnit offsetFromLogicalTopOfFirstPage(const RenderBox&) = 0;
    // Float and out-of-flow lists of the containing blocks.
    virtual void removeFloatingOrOutOfFlowChildFromBlockLists(RenderBox&) = 0;
    // A float whose layer stopped self-painting is painted by an ancestor float list entry.
    virtual void updateFloatPainterAfterSelfPaintingLayerChange(RenderBox&) = 0;
    // The inline size of the containing block of an out-of-flow positioned box.
    virtual LayoutUnit outOfFlowContainingInlineSize(const RenderBox&) = 0;
    // Whether the containing block stretches this box in its block axis (flex and grid items): the only layout query the
    // lower content-width invalidation needs.
    virtual bool hasStretchedLogicalHeight(const RenderBox&) = 0;
    // Whether a percentage height of this box resolves against its containing block.
    virtual bool percentageLogicalHeightIsResolvable(const RenderBox&) = 0;
    // Whether the height of a box with a preferred aspect ratio follows from its width.
    virtual bool shouldComputeLogicalHeightFromAspectRatio(const RenderBox&) = 0;
    // Whether the width of a box follows from its content instead of its containing block. The style composer asks before it
    // answers a read of the width without a full layout.
    virtual bool sizesLogicalWidthToFitContent(const RenderBox&) = 0;
    // The height that percentages of the box's height and vertical insets are of. Read for used values.
    virtual LayoutUnit containingBlockLogicalHeightForContent(const RenderBox&, AvailableLogicalHeightType) = 0;
    // Layout half of the style-change notifications.
    virtual void flexItemWillBeRemoved(RenderBox&) = 0;
    virtual void removePercentHeightDescendant(RenderBox&) = 0;
    virtual void clearPercentHeightDescendantsAfterWritingModeChange(RenderBox&) = 0;
    virtual void updateShapeOutsideInfoAfterStyleChange(RenderBox&, const Style::ComputedStyle&, const Style::ComputedStyle* oldStyle, Style::Difference) = 0;
    virtual void updateGridPositionAfterStyleChange(RenderBox&, const Style::ComputedStyle&, const Style::ComputedStyle* oldStyle) = 0;
};

class RenderBoxPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintBoxDecorations(RenderBox&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void paintMask(RenderBox&, PaintInfo&, const LayoutPoint&) = 0;
    virtual void paintClippingMask(RenderBox&, PaintInfo&, const LayoutPoint&) = 0;
    // The area a mask covers. RenderLayer::localBoundingBox asks for it (bounds, overlap and repaint), so it is a
    // paint-family operation behind a lower forwarding entry rather than a direct reach into the paint stage.
    virtual LayoutRect maskClipRect(RenderBox&, const LayoutPoint& paintOffset) = 0;
    virtual void imageChanged(RenderBox&, WrappedImagePtr, const IntRect*) = 0;
    virtual bool backgroundIsKnownToBeOpaqueInRect(const RenderBox&, const LayoutRect&) = 0;
    virtual bool foregroundIsKnownToBeOpaqueInRect(const RenderBox&, const LayoutRect&, unsigned maxDepthToTest) = 0;
    virtual bool computeBackgroundIsKnownToBeObscured(RenderBox&, const LayoutPoint& paintOffset) = 0;
    // Hit testing the content of an SVG clip resource (clip-path: url(#id)) at a point in local coordinates.
    virtual bool hitTestReferenceClipContent(const RenderBox&, Element& clipPathElement, const LayoutPoint& pointInLocalCoordinates) = 0;
    // The alpha of an image drawn at pixelSize, one byte a pixel, row by row: what shape-outside makes a float's shape from.
    // Empty when the image cannot be drawn.
    virtual Vector<uint8_t> shapeImageAlpha(const RenderBox&, const Style::Image&, const FloatSize& imageSize, const IntSize& pixelSize) = 0;
    // Compositor notifications of the root and body boxes.
    virtual void rootLayerConfigurationChanged(RenderBox&) = 0;
    virtual void rootOrBodyStyleChanged(RenderBox&, const Style::ComputedStyle* oldStyle) = 0;
};

// Observability for plumbing checks: how many operations each family executed.
// Each counter lives with its own family, in that family's stage translation unit.
struct RenderBoxLayoutCounters {
    unsigned layout { 0 };
    unsigned logicalWidth { 0 };
    unsigned logicalHeight { 0 };
    unsigned availableLogicalHeight { 0 };
    unsigned positionForPoint { 0 };
    unsigned overflowFromChildren { 0 };
    unsigned intrinsicContributions { 0 };
    unsigned floatsAndOutOfFlow { 0 };
    unsigned styleNotifications { 0 };
    unsigned stretchQueries { 0 };
};
struct RenderBoxPaintCounters {
    unsigned decorations { 0 };
    unsigned masks { 0 };
    unsigned maskClipRects { 0 };
    unsigned imageChanges { 0 };
    unsigned opacityQueries { 0 };
    unsigned compositorNotifications { 0 };
    unsigned clipHitTests { 0 };
};
RenderBoxLayoutCounters renderBoxLayoutCounters();
RenderBoxPaintCounters renderBoxPaintCounters();

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderBoxLayoutFamily(RenderStageServices&);
void installRenderBoxPaintFamily(RenderStageServices&);

} // namespace WebCore
