/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2013-2014 Google Inc. All rights reserved.
 * Copyright (C) 2019 Adobe. All rights reserved.
 * Copyright (c) 2020, 2021, 2022, 2026 Igalia S.L.
 *
 * Portions are Copyright (C) 1998 Netscape Communications Corporation.
 *
 * Other contributors:
 *   Robert O'Callahan <roc+@cs.cmu.edu>
 *   David Baron <dbaron@fas.harvard.edu>
 *   Christian Biesinger <cbiesinger@web.de>
 *   Randall Jesup <rjesup@wgate.com>
 *   Roland Mainz <roland.mainz@informatik.med.uni-giessen.de>
 *   Josh Soref <timeless@mac.com>
 *   Boris Zbarsky <bzbarsky@mit.edu>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Alternatively, the contents of this file may be used under the terms
 * of either the Mozilla Public License Version 1.1, found at
 * http://www.mozilla.org/MPL/ (the "MPL") or the GNU General Public
 * License Version 2.0, found at http://www.fsf.org/copyleft/gpl.html
 * (the "GPL"), in which case the provisions of the MPL or the GPL are
 * applicable instead of those above.  If you wish to allow use of your
 * version of this file only under the terms of one of those two
 * licenses (the MPL or the GPL) and not to allow others to use your
 * version of this file under the LGPL, indicate your decision by
 * deletingthe provisions above and replace them with the notice and
 * other provisions required by the MPL or the GPL, as the case may be.
 * If you do not delete the provisions above, a recipient may use your
 * version of this file under any of the LGPL, the MPL or the GPL.
 */

// RenderLayer's paint half (G5 H): layer painting. The paint-order walk over the z-order and normal-flow
// lists, fragments, transparency layers, clip paths, filters, masks, reflections, transformed layers,
// overflow controls, and the event and accessibility regions collected while painting. These are
// RenderLayer member definitions moved here unchanged from rendering/RenderLayer.cpp, which keeps the
// layer tree and its stored state; the SVG paint-order members are in RenderLayerSVGAdditionsPaint.cpp.
// The members RenderLayer.cpp forwards are defined as RenderLayer::<name>Implementation and reached
// through IntegratedRenderLayerPaint (end of file); the ones only the paint half calls keep their names.

#include "config.h"
#include "RenderLayer.h"

#include "AccessibilityRegionContext.h"
#include "BitmapImage.h"
#include "BorderShape.h"
#include "BoxLayoutShape.h"
#include "CSSFilterRenderer.h"
#include "CSSPropertyNames.h"
#include "ContainerNodeInlines.h"
#include "DebugOverlayRegions.h"
#include "DepthSortedPlanes.h"
#include "Document.h"
#include "DocumentInteraction.h"
#include "DocumentMarkerController.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FEColorMatrix.h"
#include "FEGaussianBlur.h"
#include "FEMerge.h"
#include "FloatConversion.h"
#include "FloatPoint3D.h"
#include "FloatRect.h"
#include "FloatRoundedRect.h"
#include "Gradient.h"
#include "GraphicsContext.h"
#include "GraphicsLayer.h"
#include "HTMLFormControlElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLNames.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "HitTestingTransformState.h"
#include "ImageDocument.h"
#include "InlineIteratorInlineBox.h"
#include "LegacyRenderSVGForeignObject.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGResourceClipper.h"
#include "LegacyRenderSVGRoot.h"
#include "LocalFrameViewBase.h"
#include "Logging.h"
#include "NodeRendererInlines.h"
#include "OverlapTestRequestClient.h"
#include "PlatformMouseEvent.h"
#include "ReferencedSVGResources.h"
#include "RenderAncestorIterator.h"
#include "RenderBoxInlines.h"
#include "RenderDescendantIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentContainer.h"
#include "RenderFragmentedFlow.h"
#include "RenderImage.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerFilters.h"
#include "RenderLayerInlines.h"
#include "RenderLayerModelObjectInlines.h"
#include "RenderLayerSVGAdditionsInlines.h"
#include "RenderLayerScrollableArea.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "RenderReplica.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGInline.h"
#include "RenderSVGModelObject.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceContainer.h"
#include "RenderSVGRoot.h"
#include "RenderSVGText.h"
#include "RenderSVGViewportContainer.h"
#include "RenderScrollbar.h"
#include "RenderScrollbarPart.h"
#include "RenderTableCell.h"
#include "RenderTableRow.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "RenderTreeAsText.h"
#include "RenderTreeMutationDisallowedScope.h"
#include "RenderView.h"
#include "SVGClipPathElement.h"
#include "SVGFilterElement.h"
#include "SVGNames.h"
#include "ScrollAnimator.h"
#include "ScrollSnapOffsetsInfo.h"
#include "Scrollbar.h"
#include "ScrollbarTheme.h"
#include "ScrollbarUpdateScope.h"
#include "ScrollingNodeRegistry.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "SourceGraphic.h"
#include "StyleAnimationCoordinator.h"
#include "StyleAttributeMutationScope.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "StyleResolver.h"
#include "StyleScaleTransformFunction.h"
#include "StyleTransformResolver.h"
#include "StyleTranslateTransformFunction.h"
#include "Styleable.h"
#include "StyleableRenderAdapter.h"
#include "TransformOperationData.h"
#include "TransformPaintScope.h"
#include "TransformationMatrix.h"
#include "ViewTransition.h"
#include <WebCore/RenderLayerStageClients.h>
#include <ranges>
#include <stdio.h>
#include <wtf/HexNumber.h>
#include <wtf/MonotonicTime.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

using namespace HTMLNames;

class IntegratedRenderLayerPaint final : public RenderLayerPaintClient, public RefCounted<IntegratedRenderLayerPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the layers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paint(RenderLayer& layer, GraphicsContext& context, const LayoutRect& damageRect, const LayoutSize& subpixelOffset, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRoot, OptionSet<RenderLayer::PaintLayerFlag> paintFlags, RenderLayer::SecurityOriginPaintPolicy paintPolicy, RegionContext* regionContext) final { layer.paintImplementation(context, damageRect, subpixelOffset, paintBehavior, subtreePaintRoot, paintFlags, paintPolicy, regionContext); }
    void paintLayer(RenderLayer& layer, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, OptionSet<RenderLayer::PaintLayerFlag> paintFlags) final { layer.paintLayerImplementation(context, paintingInfo, paintFlags); }
    void paintLayerWithEffects(RenderLayer& layer, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, OptionSet<RenderLayer::PaintLayerFlag> paintFlags) final { layer.paintLayerWithEffectsImplementation(context, paintingInfo, paintFlags); }
    void paintLayerByApplyingTransform(RenderLayer& layer, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, OptionSet<RenderLayer::PaintLayerFlag> paintFlags, const LayoutSize& translationOffset) final { layer.paintLayerByApplyingTransformImplementation(context, paintingInfo, paintFlags, translationOffset); }
    void paintLayerContents(RenderLayer& layer, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, OptionSet<RenderLayer::PaintLayerFlag> paintFlags, std::optional<WTF::Range<unsigned>> svgPaintOrderItemRange) final { layer.paintLayerContentsImplementation(context, paintingInfo, paintFlags, svgPaintOrderItemRange); }
    void paintResourceLayerForSVG(RenderLayer& layer, GraphicsContext& context, const AffineTransform& layerContentTransform) final { layer.paintResourceLayerForSVGImplementation(context, layerContentTransform); }

    // Painting in space (CSS Transforms 2): perspective, preserve-3d and hidden back faces. These are here and not
    // members of RenderLayer because only the painters need them.
    static bool paintsAs3DRenderingContext(RenderLayer&, const RenderLayer::LayerPaintingInfo&);
    static void paint3DRenderingContext(RenderLayer& root, const TransformationMatrix&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, OptionSet<RenderLayer::PaintLayerFlag>);
    static TransformationMatrix perspectiveFromParent(const RenderLayer&, const RenderLayer* rootLayer, const LayoutSize& translationOffset);
    static LayoutRect boundsOfChildrenInPerspective(const RenderLayer&, const RenderLayer::LayerPaintingInfo&, const LayoutRect& flatBounds);
    static bool sharesSpaceWithParent(const RenderLayer&);

    // `backdrop-filter` (Filter Effects 2). A compositor filters what it has composed behind a layer. Here the painter copies
    // what has been painted so far, filters it and draws it where the layer begins.
    struct Backdrop;
    static std::optional<Backdrop> captureBackdrop(RenderLayer&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, const LayerFragments&);
    static void drawBackdrop(RenderLayer&, const Backdrop&, GraphicsContext&, const RenderLayer::LayerPaintingInfo&, OptionSet<PaintBehavior>, const LayerFragments&);
    static bool paintsBackdropFilter(const RenderLayer&);
    static bool hasBackdropFilterWithRoot(const RenderLayer& root);

private:
    static Path backdropShape(const RenderLayer&, const RenderLayer::LayerPaintingInfo&, const LayerFragments&);

    struct PlaneContent;
    struct PlaneCollection;
    static void collectPlanes(RenderLayer&, const TransformationMatrix&, const RenderLayer::LayerPaintingInfo&, PlaneCollection&);
};

RenderLayer* RenderLayer::transparentPaintingAncestor(const LayerPaintingInfo& info)
{
    if (this == info.rootLayer || isComposited() || paintsIntoProvidedBacking())
        return nullptr;
    for (auto* ancestor = parent(); ancestor; ancestor = ancestor->parent()) {
        if (ancestor->isStackingContext()) {
            if (ancestor->isComposited() || ancestor->paintsIntoProvidedBacking())
                return nullptr;
            if (ancestor->isTransparent())
                return ancestor;
        }
        if (ancestor == info.rootLayer)
            return nullptr;
    }
    return nullptr;
}

static bool hasDescendantInSpace(const RenderLayer& layer)
{
    for (auto* child = layer.firstChild(); child; child = child->nextSibling()) {
        if (child->has3DTransform() || hasDescendantInSpace(*child))
            return true;
    }
    return false;
}

// With `mask-clip: no-clip` a mask does not hide what lies outside the element's box.
static bool hasUnclippedMask(const RenderElement& renderer)
{
    return renderer.hasMask() && std::ranges::any_of(renderer.style().maskLayers().usedValues(), [](auto& layer) {
        return layer.hasImage() && layer.clip() == FillBox::NoClip;
    });
}

void RenderLayer::beginTransparencyLayers(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, const LayoutRect& dirtyRect)
{
    if (context.paintingDisabled() || (paintsWithTransparency(paintingInfo.paintBehavior) && m_usedTransparency))
        return;

    if (auto* ancestor = transparentPaintingAncestor(paintingInfo))
        ancestor->beginTransparencyLayers(context, paintingInfo, dirtyRect);

    if (paintsWithTransparency(paintingInfo.paintBehavior)) {
        ASSERT(isStackingContext());
        m_usedTransparency = true;
        if (canPaintTransparencyWithSetOpacity() && !hasBackdropFilter()) {
            m_savedAlphaForTransparency = context.alpha();
            context.setAlpha(context.alpha() * renderer().opacity());
            return;
        }
        context.save();
        LayoutRect adjustedClipRect = transparencyClipBox(*this, paintingInfo.rootLayer, PaintingTransparencyClipBox, RootOfTransparencyClipBox, paintingInfo.paintBehavior, &dirtyRect);
        // The clip only bounds the transparency layer. It must not cut what the layer's box does not tell: content that
        // is seen in perspective, and the antialiased edges of content that is not aligned with the pixels.
        if (hasDescendantInSpace(*this) || hasUnclippedMask(renderer()))
            adjustedClipRect = dirtyRect;
        if (!context.getCTM().isIdentityOrTranslation())
            adjustedClipRect.inflate(1);
        adjustedClipRect.move(paintingInfo.subpixelOffset);
        auto snappedClipRect = snapRectToDevicePixelsIfNeeded(adjustedClipRect, renderer());
        context.clip(snappedClipRect);

        bool usesCompositeOperation = hasBlendMode() && !(renderer().isLegacyRenderSVGRoot() && parent() && parent()->isRenderViewLayer());
        if (usesCompositeOperation)
            context.setCompositeOperation(context.compositeOperation(), blendMode());

        context.beginTransparencyLayer(renderer().opacity());

        if (usesCompositeOperation)
            context.setCompositeOperation(context.compositeOperation(), BlendMode::Normal);

#ifdef REVEAL_TRANSPARENCY_LAYERS
        context.setFillColor(SRGBA<uint8_t> { 0, 0, 128, 51 });
        context.fillRect(pixelSnappedClipRect);
#endif
    }
}

void RenderLayer::paintImplementation(GraphicsContext& context, const LayoutRect& damageRect, const LayoutSize& subpixelOffset, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRoot, OptionSet<PaintLayerFlag> paintFlags, SecurityOriginPaintPolicy paintPolicy, RegionContext* regionContext)
{
    OverlapTestRequestMap overlapTestRequests;

    LayerPaintingInfo paintingInfo(this, enclosingIntRect(damageRect), paintBehavior, subpixelOffset, subtreePaintRoot, &overlapTestRequests, paintPolicy == SecurityOriginPaintPolicy::AccessibleOriginOnly);
    if (regionContext) {
        paintingInfo.regionContext = regionContext;
        if (is<EventRegionContext>(regionContext))
            paintFlags.add(RenderLayer::PaintLayerFlag::CollectingEventRegion);
    }
    paintLayer(context, paintingInfo, paintFlags);

    for (auto& widget : overlapTestRequests.keys())
        widget->setOverlapTestResult(false);
}

void RenderLayer::clipToRect(GraphicsContext& context, GraphicsContextStateSaver& stateSaver, RegionContextStateSaver& regionContextStateSaver, const LayerPaintingInfo& paintingInfo, OptionSet<PaintBehavior> paintBehavior, const ClipRect& clipRect, BorderRadiusClippingRule rule)
{
    bool needsClipping = !clipRect.isInfinite() && clipRect.rect() != paintingInfo.paintDirtyRect;
    if (needsClipping || clipRect.affectedByRadius())
        stateSaver.save();

    if (needsClipping) {
        LayoutRect adjustedClipRect = clipRect.rect();
        adjustedClipRect.move(paintingInfo.subpixelOffset);
        auto snappedClipRect = snapRectToDevicePixelsIfNeeded(adjustedClipRect, renderer());
        context.clip(snappedClipRect);
        regionContextStateSaver.pushClip(enclosingIntRect(snappedClipRect));
    }

    if (clipRect.affectedByRadius())
        applyAncestorClippingForBorderRadius(context, paintingInfo, paintBehavior, rule);
}

// A box that clips one axis only has no corners to round (CSS Overflow 3, 3.1).
static bool overflowClipHasRoundedCorners(const RenderLayerModelObject& renderer)
{
    return renderer.hasNonVisibleOverflow() && renderer.style().border().hasBorderRadius()
        && renderer.effectiveOverflowX() != Overflow::Visible && renderer.effectiveOverflowY() != Overflow::Visible;
}

void RenderLayer::applyAncestorClippingForBorderRadius(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintBehavior> paintBehavior, BorderRadiusClippingRule rule)
{
    float deviceScaleFactor = renderer().document().deviceScaleFactor();

    // If the clip rect has been tainted by a border radius, then we have to walk up our layer chain applying the clips from
    // any layers with overflow. The condition for being able to apply these clips is that the overflow object be in our
    // containing block chain so we check that also.
    for (RenderLayer* layer = rule == IncludeSelfForBorderRadius ? this : parent(); layer; layer = layer->parent()) {
        if (paintBehavior.contains(PaintBehavior::CompositedOverflowScrollContent) && layer->usesCompositedScrolling())
            break;

        if (overflowClipHasRoundedCorners(layer->renderer()) && ancestorLayerIsInContainingBlockChain(*layer)) {
            auto adjustedClipRect = LayoutRect { LayoutPoint { layer->offsetFromAncestor(paintingInfo.rootLayer, AdjustForColumns) }, layer->rendererBorderBoxRect().size() };
            adjustedClipRect.move(paintingInfo.subpixelOffset);
            auto borderShape = BorderShape::shapeForBorderRect(layer->renderer().style(), adjustedClipRect);
            if (borderShape.innerShapeContains(paintingInfo.paintDirtyRect))
                context.clip(snapRectToDevicePixels(intersection(paintingInfo.paintDirtyRect, adjustedClipRect), deviceScaleFactor));
            else
                borderShape.clipToInnerShape(context, deviceScaleFactor);
        }

        if (layer == paintingInfo.rootLayer)
            break;
    }
}

static void performOverlapTests(OverlapTestRequestMap& overlapTestRequests, const RenderLayer* rootLayer, const RenderLayer* layer)
{
    if (overlapTestRequests.isEmpty())
        return;

    Vector<OverlapTestRequestClient*> overlappedRequestClients;
    LayoutRect boundingBox = layer->boundingBox(rootLayer, layer->offsetFromAncestor(rootLayer));
    for (auto& request : overlapTestRequests) {
        if (!boundingBox.intersects(request.value))
            continue;

        request.key->setOverlapTestResult(true);
        overlappedRequestClients.append(request.key);
    }
    for (auto* client : overlappedRequestClients)
        overlapTestRequests.remove(client);
}

static inline bool NODELETE shouldDoSoftwarePaint(const RenderLayer* layer, bool paintingReflection)
{
    return paintingReflection && !layer->has3DTransform();
}

static inline bool NODELETE shouldSuppressPaintingLayer(RenderLayer* layer)
{
    // Avoid painting all layers if the document is in a state where visual updates aren't allowed.
    // A full repaint will occur in Document::setVisualUpdatesAllowed(bool) if painting is suppressed here.
    if (!layer->renderer().document().visualUpdatesAllowed())
        return true;

    return false;
}

static inline bool NODELETE paintForFixedRootBackground(const RenderLayer* layer, OptionSet<RenderLayer::PaintLayerFlag> paintFlags)
{
    return layer->renderer().isDocumentElementRenderer() && (paintFlags & RenderLayer::PaintLayerFlag::PaintingRootBackgroundOnly);
}

void RenderLayer::paintLayerImplementation(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags)
{
    auto shouldContinuePaint = [&] () {
        return backing()->paintsIntoWindow()
            || backing()->paintsIntoCompositedAncestor()
            || shouldDoSoftwarePaint(this, paintFlags.contains(PaintLayerFlag::PaintingReflection))
            || paintForFixedRootBackground(this, paintFlags);
    };

    auto paintsIntoDifferentCompositedDestination = [&]() {
        if (paintsIntoProvidedBacking())
            return true;
    
        if (isComposited() && !shouldContinuePaint())
            return true;

        return false;
    };
    
    if (paintsIntoDifferentCompositedDestination()) {
        if (!context.performingPaintInvalidation() && !(paintingInfo.paintBehavior & PaintBehavior::FlattenCompositingLayers))
            return;

        paintFlags.add(PaintLayerFlag::TemporaryClipRects);
    }

    if (viewportConstrainedNotCompositedReason() == NotCompositedForBoundsOutOfView && !(paintingInfo.paintBehavior & PaintBehavior::Snapshotting)) {
        // Don't paint out-of-view viewport constrained layers (when doing prepainting) because they will never be visible
        // unless their position or viewport size is changed.
        ASSERT(renderer().isFixedPositioned());
        return;
    }

    paintLayerWithEffects(context, paintingInfo, paintFlags);
}

void RenderLayer::paintLayerWithEffectsImplementation(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags)
{
    // Non self-painting leaf layers don't need to be painted as their renderer() should properly paint itself.
    if (!isSelfPaintingLayer() && !hasSelfPaintingLayerDescendant())
        return;

    if (shouldSuppressPaintingLayer(this))
        return;

    // If this layer is totally invisible then there is nothing to paint.
    if (!renderer().opacity()
        && !is<AccessibilityRegionContext>(paintingInfo.regionContext)
        && !paintFlags.contains(PaintLayerFlag::CollectingEventRegion)) {
        // However, we do want to continue painting for accessibility paints, as we still need accurate
        // geometry for opacity:0 things. It's very common to make form controls "screenreader-only" via
        // CSS, often involving opacity:0, while positioning some other visual-only / mouse-only control in
        // its place. Having the correct geometry is vital for ensuring VoiceOver can still press these
        // controls. We need to paint if we are collecting event regions as well to ensure that elements
        // with opacity:0 are included.
        return;
    }

    if (paintsWithTransparency(paintingInfo.paintBehavior))
        paintFlags.add(PaintLayerFlag::HaveTransparency);

    // PaintLayerFlag::AppliedTransform is used in RenderReplica, to avoid applying the transform twice.
    if ((paintsWithTransform(paintingInfo.paintBehavior) || IntegratedRenderLayerPaint::paintsAs3DRenderingContext(*this, paintingInfo)) && !(paintFlags & PaintLayerFlag::AppliedTransform)) {
        TransformationMatrix layerTransform = renderableTransform(paintingInfo.paintBehavior);
        // If the transform can't be inverted, then don't paint anything.
        if (!layerTransform.isInvertible())
            return;

        // If we have a transparency layer enclosing us and we are the root of a transform, then we need to establish the transparency
        // layer from the parent now, assuming there is a parent
        if (paintFlags & PaintLayerFlag::HaveTransparency) {
            if (this != paintingInfo.rootLayer && parent())
                parent()->beginTransparencyLayers(context, paintingInfo, paintingInfo.paintDirtyRect);
            else
                beginTransparencyLayers(context, paintingInfo, paintingInfo.paintDirtyRect);
        }

        if (enclosingPaginationLayer(ExcludeCompositedPaginatedLayers)) {
            paintTransformedLayerIntoFragments(context, paintingInfo, paintFlags);
            return;
        }

        // Make sure the parent's clip rects have been calculated.
        ClipRect clipRect = paintingInfo.paintDirtyRect;
        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(paintingInfo.regionContext);
        if (parent()) {
            auto options = paintFlags.contains(PaintLayerFlag::PaintingOverflowContents) ? clipRectOptionsForPaintingOverflowContents : clipRectDefaultOptions;
            if (shouldHaveFiltersForPainting(context, paintFlags, paintingInfo.paintBehavior))
                options.add(ClipRectsOption::OutsideFilter);
            if (paintFlags & PaintLayerFlag::TemporaryClipRects)
                options.add(ClipRectsOption::Temporary);
            auto clipRectsContext = ClipRectsContext(paintingInfo.rootLayer, PaintingClipRects, options);
            clipRect = backgroundClipRect(clipRectsContext);
            clipRect.intersect(paintingInfo.paintDirtyRect);
        
            OptionSet<PaintBehavior> paintBehavior = PaintBehavior::Normal;
            if (paintFlags.contains(PaintLayerFlag::PaintingOverflowContents))
                paintBehavior.add(PaintBehavior::CompositedOverflowScrollContent);

            // Always apply SVG viewport clipping in coordinate system before the SVG viewBox transformation is applied.
            if (CheckedPtr svgRoot = dynamicDowncast<RenderSVGRoot>(renderer())) {
                if (svgRoot->shouldApplyViewportClip()) {
                    auto newRect = svgRoot->borderBoxRect();

                    auto offsetFromParent = offsetFromAncestor(clipRectsContext.rootLayer);
                    auto offsetForThisLayer = offsetFromParent + paintingInfo.subpixelOffset;
                    auto devicePixelSnappedOffsetForThisLayer = toFloatSize(roundPointToDevicePixels(toLayoutPoint(offsetForThisLayer), renderer().document().deviceScaleFactor()));
                    newRect.move(devicePixelSnappedOffsetForThisLayer.width(), devicePixelSnappedOffsetForThisLayer.height());

                    clipRect.intersect(newRect);
                }
            }

            // Push the parent coordinate space's clip.
            parent()->clipToRect(context, stateSaver, regionContextStateSaver, paintingInfo, paintBehavior, clipRect);
        }

        paintLayerByApplyingTransform(context, paintingInfo, paintFlags);
        return;
    }
    
    paintLayerContentsAndReflection(context, paintingInfo, paintFlags);
}

void RenderLayer::paintLayerContentsAndReflection(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags)
{
    ASSERT(isSelfPaintingLayer() || hasSelfPaintingLayerDescendant());

    auto localPaintFlags = paintFlags - OptionSet<PaintLayerFlag> { PaintLayerFlag::AppliedTransform, PaintLayerFlag::PaintingOverflowContentsRoot };

    // Paint the reflection first if we have one.
    if (m_reflection && !m_paintingInsideReflection) {
        // Mark that we are now inside replica painting.
        m_paintingInsideReflection = true;
        reflectionLayer()->paintLayer(context, paintingInfo, localPaintFlags | PaintLayerFlag::PaintingReflection);
        m_paintingInsideReflection = false;
    }

    localPaintFlags.add(paintLayerPaintingCompositingAllPhasesFlags());
    paintLayerContents(context, paintingInfo, localPaintFlags);
}

bool RenderLayer::setupFontSubpixelQuantization(GraphicsContext& context, bool& didQuantizeFonts)
{
    if (context.paintingDisabled())
        return false;

    CheckedPtr box = dynamicDowncast<RenderBox>(renderer());
    if (!box)
        return false;

    bool documentScrollsOnMainThread = [&]() {
        CheckedRef frameView = renderer().view().frameView();
#if ENABLE(ASYNC_SCROLLING)
        if (auto* scrollingCoordinator = viewHost().scrollingNodeRegistry())
            return scrollingCoordinator->shouldUpdateScrollLayerPositionSynchronously(frameView);
#endif
        if (frameView->isScrollableOrRubberbandable())
            return true;

        return false;
    }();

    bool contentScrollsByPainting = box->hasScrollableOverflow() && !usesCompositedScrolling();
    bool isZooming = !viewHost().hasStablePageScaleFactor();
    if (documentScrollsOnMainThread || contentScrollsByPainting || isZooming) {
        didQuantizeFonts = context.shouldSubpixelQuantizeFonts();
        context.setShouldSubpixelQuantizeFonts(false);
        return true;
    }
    return false;
}

// The box `clip-path` measures from, for a box or an inline (CSS Masking 1, 5.1), with the corners that `border-radius`
// and `corner-shape` give it. The box is the inner edge of the shape.
static BorderShape clipPathReferenceShape(const RenderBoxModelObject& renderer, const LayoutRect& borderBox, CSSBoxType boxType)
{
    CheckedRef style = renderer.style();
    switch (boxType) {
    case CSSBoxType::MarginBox: {
        CheckedPtr box = dynamicDowncast<RenderBox>(renderer);
        LayoutRect marginBox;
        if (box) {
            marginBox = box->marginBoxRect();
            marginBox.moveBy(borderBox.location());
        } else {
            marginBox = borderBox;
            marginBox.expand(LayoutBoxExtent { renderer.marginTop(), renderer.marginRight(), renderer.marginBottom(), renderer.marginLeft() });
        }
        auto shape = BorderShape::shapeForOffsetRect(style, borderBox, marginBox, { });
        // The corners of a margin box grow less than the box, the smaller their radius is (CSS Shapes 1, 3.2).
        if (box)
            shape.setRadii(computeRoundedRectForBoxShape(CSSBoxType::MarginBox, *box).radii());
        return shape.shapeWithBorderWidths({ });
    }
    case CSSBoxType::PaddingBox:
        return BorderShape::shapeForBorderRect(style, borderBox);
    case CSSBoxType::FillBox:
    case CSSBoxType::ContentBox:
        return renderer.borderShapeForContentClipping(borderBox);
    case CSSBoxType::BorderBox:
    case CSSBoxType::StrokeBox:
    case CSSBoxType::ViewBox:
    case CSSBoxType::BoxMissing:
        break;
    }
    return BorderShape::shapeForBorderRect(style, borderBox).shapeWithBorderWidths({ });
}

// An inline on one line is measured by its box. For one that is broken over several lines, WebKit takes the rectangle around
// all its boxes; the specification does not say which box to take.
static LayoutRect boxOfInline(const RenderInline& renderer)
{
    auto box = InlineIterator::lineLeftmostInlineBoxFor(renderer);
    if (!box)
        return { };
    if (box->nextInlineBoxLineRightward())
        return renderer.linesBoundingBox();
    return LayoutRect { box->visualRect() };
}

void RenderLayer::setupClipPath(GraphicsContext& context, GraphicsContextStateSaver& stateSaver, RegionContextStateSaver& regionContextStateSaver, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag>& paintFlags, const LayoutSize& offsetFromRoot)
{
    bool isCollectingEventRegion = paintFlags.contains(PaintLayerFlag::CollectingEventRegion);
    if (!renderer().hasClipPath() || (context.paintingDisabled() && !isCollectingEventRegion) || paintingInfo.paintDirtyRect.isEmpty())
        return;

    if (m_svgData && setupClipPathIfNeededForSVG(paintFlags))
        return;

    auto clippedContentBounds = calculateLayerBounds(paintingInfo.rootLayer, offsetFromRoot, { UseLocalClipRectIfPossible });

    auto& style = renderer().style();
    LayoutSize paintingOffsetFromRoot = LayoutSize(snapSizeToDevicePixel(offsetFromRoot + paintingInfo.subpixelOffset, LayoutPoint(), renderer().document().deviceScaleFactor()));
    ASSERT(!WTF::holdsAlternative<CSS::Keyword::None>(style.clipPath()));
    CheckedPtr inlineRenderer = dynamicDowncast<RenderInline>(renderer());
    if (WTF::holdsAlternative<Style::BasicShapePath>(style.clipPath()) || (WTF::holdsAlternative<Style::BoxPath>(style.clipPath()) && is<RenderBoxModelObject>(renderer()))) {
        auto [path, windRule] = [&] -> std::pair<Path, WindRule> {
            CheckedPtr boxModelRenderer = dynamicDowncast<RenderBoxModelObject>(renderer());
            float deviceScaleFactor = renderer().document().deviceScaleFactor();
            auto borderBox = inlineRenderer ? boxOfInline(*inlineRenderer) : rendererBorderBoxRect();
            borderBox.move(paintingOffsetFromRoot);
            return WTF::switchOn(style.clipPath(),
                [&](const Style::BoxPath& boxPath) -> std::pair<Path, WindRule> {
                    return { clipPathReferenceShape(*boxModelRenderer, borderBox, boxPath.referenceBox()).pathForInnerShape(deviceScaleFactor), WindRule::NonZero };
                },
                [&](const Style::BasicShapePath& shape) -> std::pair<Path, WindRule> {
                    if (!inlineRenderer)
                        return computeClipPath(paintingOffsetFromRoot, clippedContentBounds);
                    auto referenceBox = clipPathReferenceShape(*boxModelRenderer, borderBox, shape.referenceBox()).snappedInnerRect(deviceScaleFactor);
                    return { Style::path(shape.shape(), referenceBox, style.usedZoomForLength()), Style::windRule(shape.shape()) };
                },
                [&](const auto&) -> std::pair<Path, WindRule> {
                    return { Path(), WindRule::NonZero };
                }
            );
        }();

        if (isCollectingEventRegion) {
            regionContextStateSaver.pushClip(path);
            return;
        }

        stateSaver.save();
        context.clipPath(path, windRule);
        return;
    }

    if (auto* svgClipper = renderer().svgClipperResourceFromStyle()) {
        RefPtr graphicsElement = svgClipper->shouldApplyPathClipping();
        if (!graphicsElement) {
            paintFlags.add(PaintLayerFlag::PaintingSVGClippingMask);
            return;
        }

        stateSaver.save();
        FloatRect svgReferenceBox;
        FloatSize coordinateSystemOriginTranslation;
        if (renderer().isSVGLayerAwareRenderer()) {
            ASSERT(paintingInfo.subpixelOffset.isZero());
            auto boundingBoxTopLeftCorner = renderer().nominalSVGLayoutLocation();
            svgReferenceBox = renderer().objectBoundingBox();
            coordinateSystemOriginTranslation = toLayoutPoint(offsetFromRoot) - boundingBoxTopLeftCorner;
        } else {
            auto clipPathObjectBoundingBox = referenceBoxRectForClipPath(CSSBoxType::BorderBox, offsetFromRoot, clippedContentBounds);
            svgReferenceBox = snapRectToDevicePixels(LayoutRect(clipPathObjectBoundingBox), renderer().document().deviceScaleFactor());
        }

        if (!coordinateSystemOriginTranslation.isZero())
            context.translate(coordinateSystemOriginTranslation);

        svgClipper->applyPathClipping(context, renderer(), svgReferenceBox, *graphicsElement);

        if (!coordinateSystemOriginTranslation.isZero())
            context.translate(-coordinateSystemOriginTranslation);
        return;
    }

    if (auto* svgClipper = renderer().legacySVGClipperResourceFromStyle()) {
        // Use the border box as the reference box, even though this is not clearly specified: https://github.com/w3c/csswg-drafts/issues/5786.
        auto referenceBox = referenceBoxRectForClipPath(CSSBoxType::BorderBox, offsetFromRoot, clippedContentBounds);
        if (inlineRenderer) {
            auto borderBox = boxOfInline(*inlineRenderer);
            borderBox.move(offsetFromRoot);
            referenceBox = borderBox;
        }
        auto snappedReferenceBox = snapRectToDevicePixelsIfNeeded(referenceBox, renderer());
        auto offset = snappedReferenceBox.location();

        auto snappedClippingBounds = snapRectToDevicePixelsIfNeeded(clippedContentBounds, renderer());
        snappedClippingBounds.moveBy(-offset);

        stateSaver.save();
        context.translate(offset);
        svgClipper->applyClippingToContext(context, renderer(), { { }, referenceBox.size() }, snappedClippingBounds, renderer().style().usedZoom());
        context.translate(-offset);

        // FIXME: Support event regions.
    }
}

bool RenderLayer::shouldHaveFiltersForPainting(GraphicsContext& context, OptionSet<PaintLayerFlag> paintFlags, OptionSet<PaintBehavior> paintBehavior) const
{
    if (context.paintingDisabled())
        return false;

    if (paintFlags & PaintLayerFlag::PaintingOverlayScrollbars)
        return false;

    if (!shouldPaintWithFilters(paintBehavior))
        return false;

    return true;
}

RenderLayerFilters* RenderLayer::filtersForPainting(GraphicsContext& context, OptionSet<PaintLayerFlag> paintFlags, OptionSet<PaintBehavior> paintBehavior)
{
    if (!shouldHaveFiltersForPainting(context, paintFlags, paintBehavior))
        return nullptr;

    return static_cast<RenderLayerFilters*>(ensureLayerFilters()); // createLayerFilters() in FilterPainting.cpp makes them.
}

GraphicsContext* RenderLayer::setupFilters(GraphicsContext& destinationContext, LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag>& paintFlags, const LayoutSize& offsetFromRoot, const ClipRect& backgroundRect)
{
    auto* paintingFilters = filtersForPainting(destinationContext, paintFlags, paintingInfo.paintBehavior);
    if (!paintingFilters)
        return nullptr;

    LayoutRect filterRepaintRect = paintingFilters->dirtySourceRect();
    filterRepaintRect.move(offsetFromRoot);

    auto rootRelativeBounds = calculateLayerBounds(paintingInfo.rootLayer, offsetFromRoot, { });
    rootRelativeBounds.unite(IntegratedRenderLayerPaint::boundsOfChildrenInPerspective(*this, paintingInfo, rootRelativeBounds));

    // When the filter is applied via a transparency layer directly on the destination context (e.g. CG drop-shadow),
    // the switcher doesn't consult applyFilters's clipToRect path, so the ancestor border-radius clip would be lost.
    // Provide a callback that applies that rounded clip on the destination before the transparency layer begins.
    Function<void(GraphicsContext&)> applyAdditionalDestinationClip;
    if (backgroundRect.affectedByRadius()) {
        applyAdditionalDestinationClip = [checkedThis = CheckedPtr { this }, &paintingInfo](GraphicsContext& context) {
            checkedThis->applyAncestorClippingForBorderRadius(context, paintingInfo, paintingInfo.paintBehavior);
        };
    }

    GraphicsContext* filterContext = paintingFilters->beginFilterEffect(renderer(), destinationContext, paintingInfo.paintBehavior, enclosingIntRect(rootRelativeBounds), enclosingIntRect(paintingInfo.paintDirtyRect), enclosingIntRect(filterRepaintRect),
        backgroundRect.rect(), applyAdditionalDestinationClip);
    if (!filterContext)
        return nullptr;

    paintingInfo.paintDirtyRect = paintingFilters->repaintRect();
    if (paintingFilters->hasFilterThatMovesPixels()) {
        m_suppressAncestorClippingInsideFilter = true;
        paintFlags.add(PaintLayerFlag::TemporaryClipRects);
    }
    paintingInfo.requireSecurityOriginAccessForWidgets = paintingFilters->hasFilterThatShouldBeRestrictedBySecurityOrigin();

    return filterContext;
}

void RenderLayer::applyFilters(GraphicsContext& originalContext, const LayerPaintingInfo& paintingInfo, OptionSet<PaintBehavior> behavior, const ClipRect& backgroundRect)
{
    GraphicsContextStateSaver stateSaver(originalContext, false);
    Ref filters = static_cast<RenderLayerFilters&>(*m_filters);
    bool needsClipping = filters->hasSourceImage();

    m_suppressAncestorClippingInsideFilter = false;

    if (needsClipping) {
        RegionContextStateSaver regionContextStateSaver(paintingInfo.regionContext);

        clipToRect(originalContext, stateSaver, regionContextStateSaver, paintingInfo, behavior, backgroundRect);
    }

    filters->applyFilterEffect(originalContext);
}

struct IntegratedRenderLayerPaint::Backdrop {
    // The copy is made and drawn in coordinates that begin here, so that its pixels are those of the picture.
    FloatPoint origin;
    // Where to draw it, when that is not the shape of the layer.
    std::optional<FloatRect> wholePixels;
};

bool IntegratedRenderLayerPaint::paintsBackdropFilter(const RenderLayer& layer)
{
    // Behind the root element there is only the canvas.
    return layer.hasBackdropFilter() && !layer.renderer().isDocumentElementRenderer() && layer.renderer().style().usedVisibility() == Visibility::Visible;
}

// The border boxes of the layer in all its fragments. Outside of them the backdrop is not filtered.
Path IntegratedRenderLayerPaint::backdropShape(const RenderLayer& layer, const RenderLayer::LayerPaintingInfo& paintingInfo, const LayerFragments& fragments)
{
    CheckedPtr renderer = dynamicDowncast<RenderBoxModelObject>(layer.renderer());
    if (!renderer)
        return { };

    auto deviceScaleFactor = renderer->document().deviceScaleFactor();
    Path path;
    for (auto& fragment : fragments) {
        if (!fragment.shouldPaintContent)
            continue;
        Vector<LayoutRect, 1> boxes;
        if (CheckedPtr inlineRenderer = dynamicDowncast<RenderInline>(*renderer)) {
            for (auto box = InlineIterator::lineLeftmostInlineBoxFor(*inlineRenderer); box; box.traverseInlineBoxLineRightward())
                boxes.append(LayoutRect { box->visualRect() });
        } else
            boxes.append(layer.rendererBorderBoxRect());

        for (auto box : boxes) {
            box.moveBy(fragment.layerBounds().location() + paintingInfo.subpixelOffset);
            if (fragments.size() == 1 && boxes.size() == 1)
                return BorderShape::shapeForBorderRect(renderer->style(), box).pathForOuterShape(deviceScaleFactor);
            // drawBackdrop() clips a single fragment. Several are drawn at once, each cut to what shows of it.
            box.intersect(fragment.dirtyBackgroundRect().rect());
            path.addRect(snapRectToDevicePixels(box, deviceScaleFactor));
        }
    }
    return path;
}

// Returns nothing when there is nothing to filter.
std::optional<IntegratedRenderLayerPaint::Backdrop> IntegratedRenderLayerPaint::captureBackdrop(RenderLayer& layer, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, const LayerFragments& fragments)
{
    auto& renderer = layer.renderer();
    auto bounds = backdropShape(layer, paintingInfo, fragments).boundingRect();
    if (bounds.isEmpty())
        return std::nullopt;

    auto scale = context.scaleFactor();
    if (scale.isEmpty())
        return std::nullopt;

    RefPtr filter = CSSFilterRenderer::create(renderer, renderer.style().backdropFilter(), { .referenceBox = { { }, bounds.size() }, .filterRegion = { { }, bounds.size() }, .scale = scale }, renderer.viewHost().preferredFilterRenderingModes(context), FilterRenderingOption::SourceTaintsOrigin, context);
    if (!filter)
        return std::nullopt;

    FloatSize blur;
    for (auto& function : filter->functions()) {
        if (RefPtr effect = dynamicDowncast<FEGaussianBlur>(function))
            blur.expand(effect->stdDeviationX(), effect->stdDeviationY());
    }

    auto matrix = context.getCTM();
    auto area = bounds;
    std::optional<FloatRect> wholePixels;
    if (!matrix.b() && !matrix.c() && matrix.a() > 0 && matrix.d() > 0) {
        auto pixels = enclosingIntRect(matrix.mapRect(bounds));
        // A pixel that an edge cuts shows some of what lies next to the box. A blur would spread that over the whole box, so
        // the box takes the pixel or leaves it.
        auto roundedPixels = roundedIntRect(matrix.mapRect(bounds));
        if (!blur.isZero() && !roundedPixels.isEmpty())
            pixels = roundedPixels;
        area = matrix.inverse()->mapRect(FloatRect { pixels });
        CheckedPtr box = dynamicDowncast<RenderBox>(renderer);
        if (!blur.isZero() && box && fragments.size() == 1 && BorderShape::shapeForBorderRect(box->style(), box->borderBoxRect()).outerShapeIsRectangular())
            wholePixels = area;
    } else if (blur.isZero())
        area.inflate(2 / std::min(scale.width(), scale.height())); // For the pixels that the edge cuts.

    // A blur takes nothing from outside the box: it sees the backdrop mirrored at the edges.
    FloatBoxExtent mirroredMargin;
    if (!blur.isZero()) {
        // Nothing that is blurred this much has details left, so fewer pixels show the same.
        static constexpr float maximumBlurInPixels = 100;
        auto reduceScale = [](float scale, float blur, float length) {
            if (blur * scale <= maximumBlurInPixels)
                return scale;
            auto reducedScale = maximumBlurInPixels / blur;
            // Whole pixels for the box, as long as it has any.
            return length * reducedScale < 1 ? reducedScale : std::round(length * reducedScale) / length;
        };
        if (!renderer.style().backdropFilter().hasReferenceFilter()) {
            scale = { reduceScale(scale.width(), blur.width(), area.width()), reduceScale(scale.height(), blur.height(), area.height()) };
            filter->setFilterScale(scale);
        }
        auto outsets = FEGaussianBlur::calculateOutsets(blur * scale);
        mirroredMargin = { outsets.top() / scale.height(), outsets.right() / scale.width(), outsets.bottom() / scale.height(), outsets.left() / scale.width() };
    }

    // The coordinates of the filter begin at the area, while the box may begin inside its first pixel.
    Backdrop backdrop { area.location(), wholePixels };
    area.setLocation({ });
    auto filterRegion = area;
    filterRegion.expand(mirroredMargin);
    filter->setFilterRegion(filterRegion); // Lowers the scale when the picture would be too large.

    GraphicsContextStateSaver stateSaver(context);
    context.translate(backdrop.origin);
    context.captureBackdrop(*filter, area, mirroredMargin);
    return backdrop;
}

void IntegratedRenderLayerPaint::drawBackdrop(RenderLayer& layer, const Backdrop& backdrop, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, OptionSet<PaintBehavior> paintBehavior, const LayerFragments& fragments)
{
    Path shape;
    if (backdrop.wholePixels)
        shape.addRect(*backdrop.wholePixels);
    else
        shape = backdropShape(layer, paintingInfo, fragments);
    GraphicsContextStateSaver stateSaver(context);
    GraphicsContextStateSaver clipStateSaver(context, false);
    if (fragments.size() == 1) {
        RegionContextStateSaver regionContextStateSaver(paintingInfo.regionContext);
        layer.clipToRect(context, clipStateSaver, regionContextStateSaver, paintingInfo, paintBehavior, fragments[0].dirtyBackgroundRect(), DoNotIncludeSelfForBorderRadius);
    }
    context.translate(backdrop.origin);
    shape.translate(-toFloatSize(backdrop.origin));
    context.drawBackdrop(shape);
}

// Whether a layer below `root` filters what has been painted since `root` began, and nothing before.
bool IntegratedRenderLayerPaint::hasBackdropFilterWithRoot(const RenderLayer& root)
{
    for (auto* child = root.firstChild(); child; child = child->nextSibling()) {
        if (paintsBackdropFilter(*child))
            return true;
        if (!child->canBeBackdropRoot() && hasBackdropFilterWithRoot(*child))
            return true;
    }
    return false;
}

void RenderLayer::paintLayerContentsImplementation(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags, std::optional<WTF::Range<unsigned>> svgPaintOrderItemRange)
{
    ASSERT(isSelfPaintingLayer() || hasSelfPaintingLayerDescendant());

    if (context.detectingContentfulPaint() && context.contentfulPaintDetected())
        return;

    auto localPaintFlags = paintFlags - PaintLayerFlag::AppliedTransform;

    bool haveTransparency = localPaintFlags.contains(PaintLayerFlag::HaveTransparency);
    bool isPaintingOverlayScrollbars = localPaintFlags.contains(PaintLayerFlag::PaintingOverlayScrollbars);
    bool isPaintingCompositedForeground = localPaintFlags.contains(PaintLayerFlag::PaintingCompositingForegroundPhase);
    bool isPaintingCompositedBackground = localPaintFlags.contains(PaintLayerFlag::PaintingCompositingBackgroundPhase);
    // This SVG container layer is painting an overlay paint-order segment, so it paints only its
    // flat-list slice. The container's own foreground and outline belong to the primary segment (the primary layer).
    bool isPaintingOverlaySVGSegment = svgPaintOrderItemRange && paintingInfo.rootLayer == this && svgPaintOrderItemRange->begin();
    bool isPaintingOverflowContents = localPaintFlags.contains(PaintLayerFlag::PaintingOverflowContents);
    bool isCollectingEventRegion = localPaintFlags.contains(PaintLayerFlag::CollectingEventRegion);
    bool isCollectingAccessibilityRegion = is<AccessibilityRegionContext>(paintingInfo.regionContext);

    bool isSelfPaintingLayer = this->isSelfPaintingLayer();
    bool isInsideSkippedSubtree = renderer().isSkippedContent();

    auto shouldSkipNonFixedTopDocumentContent = [&] {
        if (!paintingInfo.paintBehavior.contains(PaintBehavior::FixedAndStickyLayersOnly))
            return false;

        if (hasFixedAncestor() || m_hasStickyAncestor)
            return false;

        if (isViewportConstrained())
            return false;

        if (!m_renderer->viewHost().isMainFrame())
            return false;

        return true;
    };

    bool shouldPaintContent = !isInsideSkippedSubtree
        && hasVisibleContentForPainting()
        && isSelfPaintingLayer
        && !isPaintingOverlayScrollbars
        && !isCollectingEventRegion
        && !isCollectingAccessibilityRegion
        && !shouldSkipNonFixedTopDocumentContent();

    bool shouldPaintNegativeZIndexChildren = [&]() {
        if (localPaintFlags.contains(PaintLayerFlag::PaintingOverflowContainer))
            return false;

        if (localPaintFlags.contains(PaintLayerFlag::PaintingOverflowContents)) {
            // Overflow contents has the "PaintingCompositingForegroundPhase" phase,
            // but we need to paint negative z-index layers here so they scroll with the content.
            return true;
        }

        return isPaintingCompositedBackground;
    }();

    auto shouldExcludeBasedOnContainingBlock = [&]() {
        if (CheckedPtr rootAsBlock = dynamicDowncast<RenderBlock>(paintingInfo.subtreePaintRoot))
            return !rootAsBlock->isContainingBlockAncestorFor(renderer());
        return false;
    };

    if (paintingInfo.paintBehavior.contains(PaintBehavior::DraggableSnapshot) && paintingInfo.subtreePaintRoot) {
        if (paintingInfo.subtreePaintRoot->hasLayer()) {
            CheckedPtr subtreeRootLayer = paintingInfo.subtreePaintRoot->enclosingLayer();
            bool isLayerInSubtree = (this == subtreeRootLayer) || isDescendantOf(*subtreeRootLayer);

            if (!isLayerInSubtree || (paintingInfo.subtreePaintRoot != &renderer() && shouldExcludeBasedOnContainingBlock()))
                shouldPaintContent = false;
        } else if (renderer().isAbsolutelyPositioned() && paintingInfo.subtreePaintRoot != &renderer() && shouldExcludeBasedOnContainingBlock()) {
            shouldPaintContent = false;
        }
    }

    if (localPaintFlags.contains(PaintLayerFlag::PaintingRootBackgroundOnly) && !renderer().isRenderView() && !renderer().isDocumentElementRenderer()) {
        // If beginTransparencyLayers was called prior to this, ensure the transparency state is cleaned up before returning.
        if (haveTransparency && m_usedTransparency && !m_paintingInsideReflection) {
            if (m_savedAlphaForTransparency) {
                context.setAlpha(*m_savedAlphaForTransparency);
                m_savedAlphaForTransparency = std::nullopt;
            } else {
                context.endTransparencyLayer();
                context.restore();
            }
            m_usedTransparency = false;
        }

        return;
    }

    updateLayerListsIfNeeded();

    LayoutSize offsetFromRoot = offsetFromAncestor(paintingInfo.rootLayer);

    // FIXME: We shouldn't have to disable subpixel quantization for overflow clips or subframes once we scroll those
    // things on the scrolling thread.
    bool didQuantizeFonts = true;
    bool needToAdjustSubpixelQuantization = setupFontSubpixelQuantization(context, didQuantizeFonts);

    // Apply clip-path to context.
    LayoutSize columnAwareOffsetFromRoot = offsetFromRoot;
    if (renderer().enclosingFragmentedFlow() && (renderer().hasClipPath() || shouldHaveFiltersForPainting(context, paintFlags, paintingInfo.paintBehavior)))
        columnAwareOffsetFromRoot = toLayoutSize(convertToLayerCoords(paintingInfo.rootLayer, LayoutPoint(), AdjustForColumns));

    GraphicsContextStateSaver stateSaver(context, false);
    RegionContextStateSaver regionContextStateSaver(paintingInfo.regionContext);

    if (shouldApplyClipPath(paintingInfo.paintBehavior, localPaintFlags))
        setupClipPath(context, stateSaver, regionContextStateSaver, paintingInfo, localPaintFlags, columnAwareOffsetFromRoot);

    bool applySVGClippingMask = localPaintFlags.contains(PaintLayerFlag::PaintingSVGClippingMask);
    if (applySVGClippingMask)
        localPaintFlags.remove(PaintLayerFlag::PaintingSVGClippingMask);

    bool selectionAndBackgroundsOnly = paintingInfo.paintBehavior.contains(PaintBehavior::SelectionAndBackgroundsOnly);
    bool selectionOnly = paintingInfo.paintBehavior.contains(PaintBehavior::SelectionOnly);

    m_paintFrequencyTracker.track(viewHost().lastRenderingUpdateTimestamp());

    LayerFragments layerFragments;
    RenderObject* subtreePaintRootForRenderer = nullptr;

    auto paintBehavior = [&]() {
        static constexpr OptionSet flagsToCopy {
            PaintBehavior::FlattenCompositingLayers,
            PaintBehavior::Snapshotting,
            PaintBehavior::ExcludeSelection,
            PaintBehavior::ExcludeReplacedContentExceptForIFrames,
            PaintBehavior::ExcludeText,
            PaintBehavior::FixedAndStickyLayersOnly,
            PaintBehavior::DrawsHDRContent,
            PaintBehavior::IncludeDocumentMarkers,
        };
        OptionSet<PaintBehavior> paintBehavior = paintingInfo.paintBehavior & flagsToCopy;

        if (localPaintFlags.contains(PaintLayerFlag::PaintingSkipRootBackground))
            paintBehavior.add(PaintBehavior::SkipRootBackground);
        else if (localPaintFlags.contains(PaintLayerFlag::PaintingRootBackgroundOnly))
            paintBehavior.add(PaintBehavior::RootBackgroundOnly);

        // FIXME: This seems wrong. We should retain the DefaultAsynchronousImageDecode flag for all RenderLayers painted into the root tile cache.
        if ((paintingInfo.paintBehavior & PaintBehavior::DefaultAsynchronousImageDecode) && isRenderViewLayer())
            paintBehavior.add(PaintBehavior::DefaultAsynchronousImageDecode);

        if (isPaintingOverflowContents)
            paintBehavior.add(PaintBehavior::CompositedOverflowScrollContent);

        if (isCollectingEventRegion) {
            paintBehavior = paintBehavior & PaintBehavior::CompositedOverflowScrollContent;
            if (isPaintingCompositedForeground)
                paintBehavior.add(PaintBehavior::EventRegionIncludeForeground);
            if (isPaintingCompositedBackground)
                paintBehavior.add(PaintBehavior::EventRegionIncludeBackground);
        }

        return paintBehavior;
    }();

    // The backdrop is what was painted before this layer, so it is copied before anything of the layer starts, its
    // transparency included.
    std::optional<IntegratedRenderLayerPaint::Backdrop> backdrop;
    if (shouldPaintContent && isPaintingCompositedBackground && !selectionOnly && !selectionAndBackgroundsOnly && !context.paintingDisabled() && IntegratedRenderLayerPaint::paintsBackdropFilter(*this)) {
        // Opacity on an ancestor makes it the root of the backdrop.
        if (haveTransparency) {
            if (auto* ancestor = transparentPaintingAncestor(paintingInfo))
                ancestor->beginTransparencyLayers(context, paintingInfo, paintingInfo.paintDirtyRect);
        }
        LayerFragments fragments;
        auto clipRectOptions = isPaintingOverflowContents ? clipRectOptionsForPaintingOverflowContents : clipRectDefaultOptions;
        if (shouldHaveFiltersForPainting(context, paintFlags, paintBehavior))
            clipRectOptions.add(ClipRectsOption::OutsideFilter);
        if (localPaintFlags & PaintLayerFlag::TemporaryClipRects)
            clipRectOptions.add(ClipRectsOption::Temporary);
        collectFragments(fragments, paintingInfo.rootLayer, paintingInfo.paintDirtyRect, ExcludeCompositedPaginatedLayers, PaintingClipRects, clipRectOptions, offsetFromRoot);
        updatePaintingInfoForFragments(fragments, paintingInfo, localPaintFlags, shouldPaintContent, offsetFromRoot);
        backdrop = IntegratedRenderLayerPaint::captureBackdrop(*this, context, paintingInfo, fragments);
    }

    { // Scope for filter-related state changes.
        ClipRect backgroundRect;

        if (shouldHaveFiltersForPainting(context, paintFlags, paintBehavior)) {
            // When we called collectFragments() last time, paintDirtyRect was reset to represent the filter bounds.
            // Now we need to compute the backgroundRect uncontaminated by filters, in order to clip the filtered result.
            // Note that we also use paintingInfo here, not localPaintingInfo which filters also contaminated.
            LayerFragments layerFragments;
            auto clipRectOptions = isPaintingOverflowContents ? clipRectOptionsForPaintingOverflowContents : clipRectDefaultOptions;
            clipRectOptions.add(ClipRectsOption::OutsideFilter);
            if (localPaintFlags & PaintLayerFlag::TemporaryClipRects)
                clipRectOptions.add(ClipRectsOption::Temporary);
            collectFragments(layerFragments, paintingInfo.rootLayer, paintingInfo.paintDirtyRect, ExcludeCompositedPaginatedLayers, PaintingClipRects, clipRectOptions, offsetFromRoot);
            updatePaintingInfoForFragments(layerFragments, paintingInfo, localPaintFlags, shouldPaintContent, offsetFromRoot);

            // FIXME: Handle more than one fragment.
            backgroundRect = layerFragments.isEmpty() ? ClipRect() : layerFragments[0].backgroundRect();

            if (haveTransparency) {
                // If we have a filter and transparency, we have to eagerly start a transparency layer here, rather than risk a child layer lazily starts one with the wrong context.
                beginTransparencyLayers(context, paintingInfo, paintingInfo.paintDirtyRect);
            }
        }

        LayerPaintingInfo localPaintingInfo(paintingInfo);
        GraphicsContext* filterContext = setupFilters(context, localPaintingInfo, localPaintFlags, columnAwareOffsetFromRoot, backgroundRect);
        GraphicsContext& currentContext = filterContext ? *filterContext : context;

        if (filterContext)
            localPaintingInfo.paintBehavior.add(PaintBehavior::DontShowVisitedLinks);
        else if (m_svgData && hasFailedFilterForSVG()) {
            shouldPaintContent = false;
            isPaintingCompositedForeground = false;
        }

        bool shouldPaintOutline = [&]() {
            if (!isSelfPaintingLayer)
                return false;

            if (!shouldPaintContent)
                return false;

            if (isPaintingOverlayScrollbars || isCollectingEventRegion || isCollectingAccessibilityRegion)
                return false;

            // For the current layer, the outline has been painted by the primary GraphicsLayer.
            if (localPaintFlags.contains(PaintLayerFlag::PaintingOverflowContentsRoot))
                return false;

            // An overlay SVG paint-order segment paints only its child slice. The container's own
            // outline is painted once by the primary graphics layer (the primary segment).
            if (isPaintingOverlaySVGSegment)
                return false;

            // Paint outlines in the background phase for a scroll container so that they don't scroll with the content.
            // FIXME: inset outlines will have the wrong z-ordering with scrolled content. See also webkit.org/b/249457.
            if (localPaintFlags.contains(PaintLayerFlag::PaintingOverflowContainer))
                return isPaintingCompositedBackground;

            return isPaintingCompositedForeground;
        }();

        // If this layer's renderer is a child of the subtreePaintRoot, we render unconditionally, which
        // is done by passing a nil subtreePaintRoot down to our renderer (as if no subtreePaintRoot was ever set).
        // Otherwise, our renderer tree may or may not contain the subtreePaintRoot root, so we pass that root along
        // so it will be tested against as we descend through the renderers.
        if (localPaintingInfo.subtreePaintRoot && !renderer().isDescendantOf(localPaintingInfo.subtreePaintRoot))
            subtreePaintRootForRenderer = localPaintingInfo.subtreePaintRoot;

        if (localPaintingInfo.overlapTestRequests && isSelfPaintingLayer)
            performOverlapTests(*localPaintingInfo.overlapTestRequests, localPaintingInfo.rootLayer, this);

        LayoutRect paintDirtyRect = localPaintingInfo.paintDirtyRect;
        if (shouldPaintContent || shouldPaintOutline || isPaintingOverlayScrollbars || isCollectingEventRegion || isCollectingAccessibilityRegion) {
            // Collect the fragments. This will compute the clip rectangles and paint offsets for each layer fragment, as well as whether or not the content of each
            // fragment should paint.
            auto clipRectOptions = isPaintingOverflowContents ? clipRectOptionsForPaintingOverflowContents : clipRectDefaultOptions;
            if (localPaintFlags & PaintLayerFlag::TemporaryClipRects)
                clipRectOptions.add(ClipRectsOption::Temporary);
            collectFragments(layerFragments, localPaintingInfo.rootLayer, paintDirtyRect, ExcludeCompositedPaginatedLayers, PaintingClipRects, clipRectOptions, offsetFromRoot);
            updatePaintingInfoForFragments(layerFragments, localPaintingInfo, localPaintFlags, shouldPaintContent, offsetFromRoot);
        }
        
        if (backdrop) {
            if (haveTransparency)
                beginTransparencyLayers(context, paintingInfo, paintingInfo.paintDirtyRect);
            if (filterContext)
                filterContext->takeBackdropFrom(context);
            IntegratedRenderLayerPaint::drawBackdrop(*this, *backdrop, currentContext, localPaintingInfo, paintBehavior, layerFragments);
        }

        // Below a backdrop root, a backdrop holds nothing that was painted before the root. Opacity, blending, masks and
        // filters give the layer a picture of its own anyway, but the root's own backdrop is in there too.
        bool isolatesBackdrops = isPaintingCompositedBackground && isPaintingCompositedForeground && !context.paintingDisabled()
            && canBeBackdropRoot() && !isRenderViewLayer() && (backdrop || (!paintsWithTransparency(paintingInfo.paintBehavior) && !filterContext)) && IntegratedRenderLayerPaint::hasBackdropFilterWithRoot(*this);
        if (isolatesBackdrops)
            currentContext.beginTransparencyLayer(1);

        if (isPaintingCompositedBackground) {
            // Paint only the backgrounds for all of the fragments of the layer.
            if (shouldPaintContent && !selectionOnly) {
                paintBackgroundForFragments(layerFragments, currentContext, context, paintingInfo.paintDirtyRect, haveTransparency,
                    localPaintingInfo, paintBehavior, subtreePaintRootForRenderer);
            }
        }

        if (shouldPaintNegativeZIndexChildren) {
            if (m_svgData)
                paintNegativeZOrderChildrenForSVG(currentContext, paintingInfo, localPaintFlags);
            else {
                // Now walk the sorted list of children with negative z-indices.
                paintList(negativeZOrderLayers(), currentContext, paintingInfo, localPaintFlags);
            }
        }

        // The columns of a multi-column container are a layer that is painted after the outline of the container. Its spanners
        // are not in that layer, so paint the outline before the foreground to have it below the spanners as well.
        CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(renderer());
        auto paintsOutlineBelowForeground = blockFlow && blockFlow->multiColumnFlow();
        if (shouldPaintOutline && paintsOutlineBelowForeground)
            paintOutlineForFragments(layerFragments, currentContext, localPaintingInfo, paintBehavior, subtreePaintRootForRenderer);

        if (isPaintingCompositedForeground && shouldPaintContent && !isPaintingOverlaySVGSegment)
            paintForegroundForFragments(layerFragments, currentContext, context, paintingInfo.paintDirtyRect, haveTransparency, localPaintingInfo, paintBehavior, subtreePaintRootForRenderer);

        if (isCollectingEventRegion && !isInsideSkippedSubtree)
            collectEventRegionForFragments(layerFragments, currentContext, localPaintingInfo, paintBehavior);

        if (isCollectingAccessibilityRegion)
            collectAccessibilityRegionsForFragments(layerFragments, currentContext, localPaintingInfo, paintBehavior);

        if (shouldPaintOutline && !paintsOutlineBelowForeground)
            paintOutlineForFragments(layerFragments, currentContext, localPaintingInfo, paintBehavior, subtreePaintRootForRenderer);

        if (isPaintingCompositedForeground) {
            if (m_svgData)
                paintForegroundChildrenForSVG(currentContext, paintingInfo, localPaintingInfo, localPaintFlags, layerFragments, paintBehavior, subtreePaintRootForRenderer, svgPaintOrderItemRange);
            else {
                // Paint any child layers that have overflow.
                paintList(normalFlowLayers(), currentContext, paintingInfo, localPaintFlags);

                // Now walk the sorted list of children with positive z-indices.
                paintList(positiveZOrderLayers(), currentContext, localPaintingInfo, localPaintFlags);
            }
        }

        if (m_scrollableArea) {
            if (isPaintingOverlayScrollbars && m_scrollableArea->hasScrollbars())
                paintOverflowControlsForFragments(layerFragments, currentContext, localPaintingInfo);
        }

        if (isolatesBackdrops)
            currentContext.endTransparencyLayer();

        if (filterContext) {
            applyFilters(context, paintingInfo, paintBehavior, backgroundRect);
            // Painting a snapshot might have temporarily overriden the filter painting strategy,
            // make sure it gets reset.
            updateFilterPaintingStrategy();
        }
    }
    
    if (shouldPaintContent && !(selectionOnly || selectionAndBackgroundsOnly)) {
        if (shouldPaintMask(paintingInfo.paintBehavior, localPaintFlags)) {
            // Paint the mask for the fragments.
            paintMaskForFragments(layerFragments, context, paintingInfo, paintBehavior, subtreePaintRootForRenderer);
        }

        if (applySVGClippingMask || (!(paintFlags & PaintLayerFlag::PaintingCompositingMaskPhase) && (paintFlags & PaintLayerFlag::PaintingCompositingClipPathPhase))) {
            // Re-use paintChildClippingMaskForFragments to paint black for the compositing clipping mask.
            paintChildClippingMaskForFragments(layerFragments, context, paintingInfo, paintBehavior, subtreePaintRootForRenderer);
        }

        if (localPaintFlags & PaintLayerFlag::PaintingChildClippingMaskPhase) {
            // Paint the border radius mask for the fragments.
            paintChildClippingMaskForFragments(layerFragments, context, paintingInfo, paintBehavior, subtreePaintRootForRenderer);
        }
    }

    // End our transparency layer
    if (haveTransparency && m_usedTransparency && !m_paintingInsideReflection) {
        if (m_savedAlphaForTransparency) {
            context.setAlpha(*m_savedAlphaForTransparency);
            m_savedAlphaForTransparency = std::nullopt;
        } else {
            context.endTransparencyLayer();
            context.restore();
        }
        m_usedTransparency = false;
    }

    // Re-set this to whatever it was before we painted the layer.
    if (needToAdjustSubpixelQuantization)
        context.setShouldSubpixelQuantizeFonts(didQuantizeFonts);
}

// Where a layer paints: the matrix from its own coordinates to those of the layer it is painted in.
struct LayerPlacement {
    TransformationMatrix transform;
    // What is left of the layer's offset after its origin is snapped to a device pixel. Its content is painted with it.
    LayoutSize subpixelOffset;
};

static LayerPlacement placeTransformedLayer(const RenderLayer& layer, const TransformationMatrix& layerTransform, const LayoutSize& offsetForThisLayer)
{
    // This involves subtracting out the position of the layer in our current coordinate space, but preserving
    // the accumulated error for sub-pixel layout.
    // Note: The pixel-snapping logic is disabled for the whole SVG render tree, except the outermost <svg>.
    // offsetForThisLayer has the subpixel accumulation added, so that we can always snap the translateRight value to where the renderer() is supposed to be painting.
    bool snapsToPixels = rendererNeedsPixelSnapping(layer.renderer());
    FloatSize alignedOffsetForThisLayer = snapsToPixels ? toFloatSize(roundPointToDevicePixels(toLayoutPoint(offsetForThisLayer), layer.renderer().document().deviceScaleFactor())) : offsetForThisLayer;
    // We handle accumulated subpixels through nested layers here. Since the context gets translated to device pixels,
    // all we need to do is add the delta to the accumulated pixels coming from ancestor layers.
    // Translate the graphics context to the snapping position to avoid off-device-pixel positing.
    LayerPlacement placement { layerTransform, { } };
    placement.transform.translateRight(alignedOffsetForThisLayer.width(), alignedOffsetForThisLayer.height());
    // Only propagate the subpixel offsets to the descendant layers, if we're not the root
    // of a SVG subtree, where no pixel snapping is applied -- only the outermost <svg> layer
    // is pixel-snapped "as whole", if it's part of a compound document, e.g. inline SVG in HTML.
    if (snapsToPixels && !layer.renderer().isRenderSVGRoot())
        placement.subpixelOffset = offsetForThisLayer - LayoutSize(alignedOffsetForThisLayer);
    return placement;
}

// The transform of a layer, with its third dimension. PaintBehavior::FlattenCompositingLayers paints what a compositor
// would show, so unlike RenderLayer::renderableTransform() this does not flatten the transform for it.
static TransformationMatrix transformForPainting(const RenderLayer& layer, OptionSet<PaintBehavior> paintBehavior)
{
    if (!layer.transform())
        return { };
    if (paintBehavior.contains(PaintBehavior::FlattenCompositingLayers) && paintBehavior.contains(PaintBehavior::Snapshotting))
        return layer.currentTransform();
    return *layer.transform();
}

// The transform of a plane as an affine one, if it is seen without perspective. The content lies in the plane z = 0 and
// is seen along the z axis, so the third row and column do not matter.
static std::optional<TransformationMatrix> asPlanarTransform(const TransformationMatrix& transform)
{
    if (transform.m14() || transform.m24() || transform.m44() <= 0)
        return std::nullopt;
    // Rotations by a multiple of 90 degrees leave rounding noise in a product of matrices, which would turn an
    // axis-aligned plane into a slightly skewed one. Nothing smaller than float precision can be seen.
    auto factor = [&](double value) {
        value /= transform.m44();
        return std::abs(value) < std::numeric_limits<float>::epsilon() ? 0 : value;
    };
    return TransformationMatrix { AffineTransform(factor(transform.m11()), factor(transform.m12()), factor(transform.m21()), factor(transform.m22()), transform.m41() / transform.m44(), transform.m42() / transform.m44()) };
}

// The part of a plane that can show in the dirty rect.
static LayoutRect dirtyRectOnPlane(const LayoutRect& dirtyRect, const TransformationMatrix& transform)
{
    auto inverse = transform.inverse();
    if (dirtyRect.isInfinite() || !inverse)
        return dirtyRect;
    return inverse->clampedBoundsOfProjectedQuad(FloatQuad { FloatRect { dirtyRect } });
}

TransformationMatrix IntegratedRenderLayerPaint::perspectiveFromParent(const RenderLayer& layer, const RenderLayer* rootLayer, const LayoutSize& translationOffset)
{
    // Perspective applies to the element's children, not to deeper descendants (CSS Transforms 2, 9).
    CheckedPtr parent = layer.parent();
    if (&layer == rootLayer || !parent || !layer.ancestorLayerIsDOMParent(parent.get()))
        return { };
    CheckedRef style = parent->renderer().style();
    if (style->perspective().isNone())
        return { };

    // CSS Transforms 2, 9.1: a perspective closer than 1px is used as 1px.
    auto distance = std::max(1.0f, Style::evaluate<float>(style->perspective(), style->usedZoomForLength()));
    auto origin = parent->perspectiveOrigin();
    origin.moveBy(FloatPoint { parent->renderer().transformReferenceBoxRect(style).location() });
    auto parentOffset = parent->offsetFromAncestor(rootLayer) + translationOffset;
    origin.move(FloatSize { roundPointToDevicePixels(toLayoutPoint(parentOffset), parent->renderer().document().deviceScaleFactor()) - FloatPoint { } });

    TransformationMatrix perspective;
    perspective.translate(origin.x(), origin.y());
    perspective.applyPerspective(distance);
    perspective.translate(-origin.x(), -origin.y());
    return perspective;
}

// Where the children show that have the perspective of a layer. The bounds of the layer have them without it.
LayoutRect IntegratedRenderLayerPaint::boundsOfChildrenInPerspective(const RenderLayer& layer, const RenderLayer::LayerPaintingInfo& paintingInfo, const LayoutRect& flatBounds)
{
    if (layer.renderer().style().perspective().isNone() || flatBounds.isEmpty())
        return { };

    // A child that comes close to the eye covers any distance. This is far more than a page shows, unless the page itself
    // is seen in perspective, and a filter can still make a picture of it.
    const LayoutUnit furthest { 8192 };
    auto limit = flatBounds;
    limit.inflate(furthest);
    limit.intersect(paintingInfo.paintDirtyRect);

    FloatRect bounds;
    for (CheckedPtr child = layer.firstChild(); child; child = child->nextSibling()) {
        if (child->renderer().style().opacity().isTransparent())
            continue;
        auto perspective = perspectiveFromParent(*child, paintingInfo.rootLayer, paintingInfo.subpixelOffset);
        if (perspective.isIdentity())
            continue;
        auto offset = child->offsetFromAncestor(paintingInfo.rootLayer) + paintingInfo.subpixelOffset;
        auto placement = placeTransformedLayer(*child, transformForPainting(*child, paintingInfo.paintBehavior), offset);
        // Without the part that is behind the eye.
        Polygon4D shape(FloatRect { child->calculateLayerBounds(child.get(), { }, { }) }, perspective * placement.transform);
        for (unsigned i = 0; i < shape.numberOfVertices(); ++i) {
            const auto& vertex = shape.vertexAt(i);
            // A corner at the eye itself is infinitely far away.
            auto w = std::max(vertex.w, 1.0 / (1 << 14));
            FloatPoint point { clampTo<float>(vertex.x / w), clampTo<float>(vertex.y / w) };
            if (bounds.isEmpty())
                bounds = { point, FloatSize { 1, 1 } };
            else
                bounds.extend(point);
        }
    }
    return intersection(enclosingLayoutRect(bounds), limit);
}

// Whether a layer has a plane of its own in the 3D rendering context of its parent.
bool IntegratedRenderLayerPaint::sharesSpaceWithParent(const RenderLayer& layer)
{
    if (layer.participatesInPreserve3D())
        return true;
    // `will-change: transform` behaves as a transform would (CSS Will Change 1, 3).
    return layer.renderer().style().willChange().containsProperty(CSSPropertyTransform)
        && layer.ancestorLayerIsDOMParent(layer.parent()) && layer.parent()->preserves3D();
}

bool IntegratedRenderLayerPaint::paintsAs3DRenderingContext(RenderLayer& layer, const RenderLayer::LayerPaintingInfo& paintingInfo)
{
    // Regions are collected in the plane of the page, a compositor sorts its own layers, and content that is
    // fragmented into columns is painted once per column by the flat code.
    if (!layer.preserves3D() || paintingInfo.regionContext || layer.isComposited() || layer.isSVGLayer())
        return false;
    // A reflection paints the layer again from inside the layer, past the point where the planes are collected. As in
    // RenderLayerBacking, a layer with a reflection is flat.
    if (layer.hasReflection())
        return false;
    if (layer.enclosingPaginationLayerInSubtree(paintingInfo.rootLayer, RenderLayer::ExcludeCompositedPaginatedLayers) && !layer.transform())
        return false;
    // With every plane in the same place, painting in CSS order gives the same picture.
    return layer.update3DTransformedDescendantStatus() || sharesSpaceWithParent(layer);
}

// What one plane of a 3D rendering context shows.
struct IntegratedRenderLayerPaint::PlaneContent {
    enum class Part : uint8_t {
        Self, // A preserve-3d layer's own content, without its children.
        SelfBackground, // The same, when children with a negative z-index come between the two halves.
        SelfForeground,
        Child, // A flat child of the 3D rendering context, with everything in it.
        FlatDescendant, // A layer in the plane of a preserve-3d layer that is not part of the 3D rendering context itself.
    };

    RenderLayer* layer { nullptr };
    Part part { Part::Self };
    TransformationMatrix transform;
    RenderLayer::LayerPaintingInfo paintingInfo;
};

struct IntegratedRenderLayerPaint::PlaneCollection {
    // Relative to the 3D rendering context.
    LayoutRect dirtyRect;
    Vector<PlaneContent> contents;
    Vector<DepthSortedPlanes<size_t>::Plane> planes;

    void append(PlaneContent&& content, LayoutRect bounds)
    {
        // Content with no size of its own still has a place in the order.
        bounds.setWidth(std::max(bounds.width(), 1_lu));
        bounds.setHeight(std::max(bounds.height(), 1_lu));
        Polygon4D geometry(FloatRect { bounds }, content.transform);
        // Fewer vertices: the plane is behind the camera.
        if (geometry.numberOfVertices() < 3)
            return;
        content.paintingInfo.paintDirtyRect = dirtyRectOnPlane(dirtyRect, content.transform);
        planes.append({ contents.size(), WTF::move(geometry) });
        contents.append(WTF::move(content));
    }
};

void IntegratedRenderLayerPaint::collectPlanes(RenderLayer& layer, const TransformationMatrix& transform, const RenderLayer::LayerPaintingInfo& paintingInfo, PlaneCollection& collection)
{
    using Part = PlaneContent::Part;

    // Without the layer's own transform, which is part of the plane's.
    static constexpr OptionSet<RenderLayer::CalculateLayerBoundsFlag> planeBoundsFlags { RenderLayer::IncludePaintedFilterOutsets, RenderLayer::UseFragmentBoxesExcludingCompositing };

    layer.updateLayerListsIfNeeded();

    auto offset = layer.offsetFromAncestor(paintingInfo.rootLayer) + paintingInfo.subpixelOffset;
    bool showsBack = layer.renderer().style().backfaceVisibility() == BackfaceVisibility::Hidden && transform.isBackFaceVisible();

    auto appendSelf = [&](Part part) {
        if (showsBack)
            return;
        // With the shadows, outlines and text that reach out of the box: a plane that is cut shows nothing outside its bounds.
        auto bounds = layer.localBoundingBox();
        if (CheckedPtr box = dynamicDowncast<RenderBox>(layer.renderer()))
            box->flipForWritingMode(bounds);
        bounds.move(offset);
        collection.append({ &layer, part, transform, paintingInfo }, bounds);
    };

    auto appendChildren = [&](RenderLayer::LayerList children) {
        for (auto* child : children) {
            if (!sharesSpaceWithParent(*child)) {
                if (!showsBack) {
                    auto bounds = child->calculateLayerBounds(paintingInfo.rootLayer, child->offsetFromAncestor(paintingInfo.rootLayer), planeBoundsFlags | RenderLayer::IncludeSelfTransform);
                    collection.append({ child, Part::FlatDescendant, transform, paintingInfo }, bounds);
                }
                continue;
            }

            auto childTransform = transform * perspectiveFromParent(*child, paintingInfo.rootLayer, paintingInfo.subpixelOffset);
            auto childPaintingInfo = paintingInfo;
            LayoutSize childOffset = child->offsetFromAncestor(paintingInfo.rootLayer);
            if (child->paintsWithTransform(paintingInfo.paintBehavior)) {
                auto ownTransform = transformForPainting(*child, paintingInfo.paintBehavior);
                if (!ownTransform.isInvertible())
                    continue;
                auto placement = placeTransformedLayer(*child, ownTransform, childOffset + paintingInfo.subpixelOffset);
                childTransform *= placement.transform;
                childPaintingInfo.rootLayer = child;
                childPaintingInfo.subpixelOffset = placement.subpixelOffset;
                childOffset = { };
            }

            if (paintsAs3DRenderingContext(*child, childPaintingInfo)) {
                collectPlanes(*child, childTransform, childPaintingInfo, collection);
                continue;
            }
            if (child->renderer().style().backfaceVisibility() == BackfaceVisibility::Hidden && childTransform.isBackFaceVisible())
                continue;
            collection.append({ child, Part::Child, childTransform, childPaintingInfo }, child->calculateLayerBounds(childPaintingInfo.rootLayer, childOffset, planeBoundsFlags));
        }
    };

    // The order CSS paints a stacking context in (CSS2 appendix E): planes in the same place keep it.
    if (layer.hasNegativeZOrderLayers()) {
        appendSelf(Part::SelfBackground);
        appendChildren(layer.negativeZOrderLayers());
        appendSelf(Part::SelfForeground);
    } else
        appendSelf(Part::Self);
    appendChildren(layer.normalFlowLayers());
    appendChildren(layer.positiveZOrderLayers());
}

// Paints a layer with `transform-style: preserve-3d` and the layers that share its space, each in its own plane, from
// back to front (CSS Transforms 2, 5). `transform` maps the layer's coordinates to those of the context.
void IntegratedRenderLayerPaint::paint3DRenderingContext(RenderLayer& root, const TransformationMatrix& transform, GraphicsContext& context, const RenderLayer::LayerPaintingInfo& paintingInfo, OptionSet<RenderLayer::PaintLayerFlag> paintFlags)
{
    using Flag = RenderLayer::PaintLayerFlag;
    using Part = PlaneContent::Part;

    PlaneCollection collection;
    collection.dirtyRect = paintingInfo.paintDirtyRect;
    collectPlanes(root, transform, paintingInfo, collection);

    paintFlags.remove({ Flag::AppliedTransform, Flag::HaveTransparency });
    auto paintContent = [&](const PlaneContent& content, const RenderLayer::LayerPaintingInfo& paintingInfo) {
        auto& layer = *content.layer;
        switch (content.part) {
        case Part::Self:
            layer.paintLayerContentsAndReflection(context, paintingInfo, paintFlags);
            return;
        case Part::SelfBackground:
            layer.paintLayerContents(context, paintingInfo, paintFlags | Flag::PaintingCompositingBackgroundPhase);
            return;
        case Part::SelfForeground:
            layer.paintLayerContents(context, paintingInfo, paintFlags | Flag::PaintingCompositingForegroundPhase);
            return;
        case Part::Child:
            // Its transform is part of the plane's.
            layer.paintLayer(context, paintingInfo, paintFlags | Flag::AppliedTransform);
            return;
        case Part::FlatDescendant:
            layer.paintLayer(context, paintingInfo, paintFlags);
            return;
        }
    };

    DepthSortedPlanes<size_t>::paint(WTF::move(collection.planes), [&](size_t index, const auto& outline) {
        auto& content = collection.contents[index];
        GraphicsContextStateSaver stateSaver(context);
        if (outline) {
            Path visiblePart;
            for (auto& vertex : *outline)
                visiblePart.isEmpty() ? visiblePart.moveTo(vertex) : visiblePart.addLineTo(vertex);
            visiblePart.closeSubpath();
            context.clipPath(visiblePart);
        }
        if (auto planarTransform = asPlanarTransform(content.transform))
            context.concatCTM(planarTransform->toAffineTransform());
        else
            context.concatProjection(content.transform);
        paintContent(content, content.paintingInfo);
    });
}

void RenderLayer::paintLayerByApplyingTransformImplementation(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags, const LayoutSize& translationOffset)
{
    paintFlags.remove(PaintLayerFlag::PaintingOverflowContents);

    auto perspective = IntegratedRenderLayerPaint::perspectiveFromParent(*this, paintingInfo.rootLayer, translationOffset + paintingInfo.subpixelOffset);
    if (!paintsWithTransform(paintingInfo.paintBehavior)) {
        // Only the root of a 3D rendering context comes here without a transform.
        IntegratedRenderLayerPaint::paint3DRenderingContext(*this, perspective, context, paintingInfo, paintFlags);
        return;
    }

    LayoutSize offsetForThisLayer = offsetFromAncestor(paintingInfo.rootLayer) + translationOffset + paintingInfo.subpixelOffset;
    auto placement = placeTransformedLayer(*this, transformForPainting(*this, paintingInfo.paintBehavior), offsetForThisLayer);
    auto transform = perspective * placement.transform;

    if (IntegratedRenderLayerPaint::paintsAs3DRenderingContext(*this, paintingInfo)) {
        auto ownPaintingInfo = paintingInfo;
        ownPaintingInfo.rootLayer = this;
        ownPaintingInfo.subpixelOffset = placement.subpixelOffset;
        IntegratedRenderLayerPaint::paint3DRenderingContext(*this, transform, context, ownPaintingInfo, paintFlags);
        return;
    }

    if (renderer().style().backfaceVisibility() == BackfaceVisibility::Hidden && transform.isBackFaceVisible())
        return;

    if (auto planarTransform = asPlanarTransform(transform)) {
        TransformPaintScope scope(context, paintingInfo, *planarTransform, renderer().document().deviceScaleFactor(), placement.subpixelOffset, this);
        paintLayerContentsAndReflection(context, scope.transformedPaintingInfo(), paintFlags);
        return;
    }

    // Seen in perspective. The regions a RegionContext collects have no projection: they take the affine part.
    if (paintingInfo.regionContext) {
        TransformPaintScope scope(context, paintingInfo, TransformationMatrix { transform.toAffineTransform() }, renderer().document().deviceScaleFactor(), placement.subpixelOffset, this);
        paintLayerContentsAndReflection(context, scope.transformedPaintingInfo(), paintFlags);
        return;
    }
    GraphicsContextStateSaver stateSaver(context);
    context.concatProjection(transform);
    auto projectedPaintingInfo = paintingInfo;
    projectedPaintingInfo.rootLayer = this;
    projectedPaintingInfo.subpixelOffset = placement.subpixelOffset;
    projectedPaintingInfo.paintDirtyRect = dirtyRectOnPlane(paintingInfo.paintDirtyRect, transform);
    paintLayerContentsAndReflection(context, projectedPaintingInfo, paintFlags);
}

void RenderLayer::paintList(LayerList layerIterator, GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags)
{
    if (layerIterator.begin() == layerIterator.end())
        return;

    if (!hasSelfPaintingLayerDescendant())
        return;

    // The children were or will be painted as planes of the 3D rendering context (paint3DRenderingContext()).
    if (IntegratedRenderLayerPaint::paintsAs3DRenderingContext(*this, paintingInfo))
        return;

#if ASSERT_ENABLED
    LayerListMutationDetector mutationChecker(*this);
#endif

    for (auto* childLayer : layerIterator) {
        if (paintFlags.contains(PaintLayerFlag::PaintingSkipDescendantViewTransition)) {
            if (childLayer->renderer().effectiveCapturedInViewTransition())
                continue;
            if (childLayer->renderer().isViewTransitionPseudo())
                continue;
        }
        childLayer->paintLayer(context, paintingInfo, paintFlags);
    }
}

void RenderLayer::updatePaintingInfoForFragments(LayerFragments& fragments, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintLayerFlag> localPaintFlags,
    bool shouldPaintContent, const LayoutSize& offsetFromRoot)
{
    for (auto& fragment : fragments) {
        fragment.shouldPaintContent = shouldPaintContent;
        if (this != localPaintingInfo.rootLayer || !(localPaintFlags & PaintLayerFlag::PaintingOverflowContents)) {
            LayoutSize newOffsetFromRoot = offsetFromRoot + fragment.paginationOffset;
            fragment.shouldPaintContent &= intersectsDamageRect(fragment.layerBounds(), fragment.dirtyBackgroundRect().rect(), localPaintingInfo.rootLayer, newOffsetFromRoot, fragment.boundingBox());
        }
    }
}

void RenderLayer::paintTransformedLayerIntoFragments(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags)
{
    LayerFragments enclosingPaginationFragments;
    LayoutSize offsetOfPaginationLayerFromRoot;
    RenderLayer* paginatedLayer = enclosingPaginationLayer(ExcludeCompositedPaginatedLayers);
    LayoutRect transformedExtent = transparencyClipBox(*this, paginatedLayer, PaintingTransparencyClipBox, RootOfTransparencyClipBox, paintingInfo.paintBehavior);

    auto clipRectOptions = paintFlags.contains(PaintLayerFlag::PaintingOverflowContents) ? clipRectOptionsForPaintingOverflowContents : clipRectDefaultOptions;
    if (shouldHaveFiltersForPainting(context, paintFlags, paintingInfo.paintBehavior))
        clipRectOptions.add(ClipRectsOption::OutsideFilter);
    if (paintFlags & PaintLayerFlag::TemporaryClipRects)
        clipRectOptions.add(ClipRectsOption::Temporary);
    paginatedLayer->collectFragments(enclosingPaginationFragments, paintingInfo.rootLayer, paintingInfo.paintDirtyRect, ExcludeCompositedPaginatedLayers, PaintingClipRects, clipRectOptions, offsetOfPaginationLayerFromRoot, &transformedExtent);

    for (const auto& fragment : enclosingPaginationFragments) {
        // Apply the page/column clip for this fragment, as well as any clips established by layers in between us and
        // the enclosing pagination layer.
        LayoutRect clipRect = fragment.dirtyBackgroundRect().rect();
        
        // Now compute the clips within a given fragment
        if (parent() != paginatedLayer) {
            offsetOfPaginationLayerFromRoot = toLayoutSize(paginatedLayer->convertToLayerCoords(paintingInfo.rootLayer, toLayoutPoint(offsetOfPaginationLayerFromRoot)));

            auto clipRectsContext = ClipRectsContext(paginatedLayer, PaintingClipRects, clipRectOptions);
            LayoutRect parentClipRect = backgroundClipRect(clipRectsContext).rect();
            parentClipRect.move(fragment.paginationOffset + offsetOfPaginationLayerFromRoot);
            clipRect.intersect(parentClipRect);
        }

        OptionSet<PaintBehavior> paintBehavior = PaintBehavior::Normal;
        if (paintFlags.contains(PaintLayerFlag::PaintingOverflowContents))
            paintBehavior.add(PaintBehavior::CompositedOverflowScrollContent);

        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(paintingInfo.regionContext);

        parent()->clipToRect(context, stateSaver, regionContextStateSaver, paintingInfo, paintBehavior, clipRect);
        paintLayerByApplyingTransform(context, paintingInfo, paintFlags, fragment.paginationOffset);
    }
}

void RenderLayer::paintBackgroundForFragments(const LayerFragments& layerFragments, GraphicsContext& context, GraphicsContext& contextForTransparencyLayer,
    const LayoutRect& transparencyPaintDirtyRect, bool haveTransparency, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> paintBehavior,
    RenderObject* subtreePaintRootForRenderer)
{
    for (const auto& fragment : layerFragments) {
        if (!fragment.shouldPaintContent)
            continue;

        // Begin transparency layers lazily now that we know we have to paint something.
        if (haveTransparency)
            beginTransparencyLayers(contextForTransparencyLayer, localPaintingInfo, transparencyPaintDirtyRect);
    
        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

        // Paint our background first, before painting any child layers.
        // Establish the clip used to paint our background.
        clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, paintBehavior, fragment.dirtyBackgroundRect(), DoNotIncludeSelfForBorderRadius); // Background painting will handle clipping to self.

        // Paint the background.
        // FIXME: Eventually we will collect the region from the fragment itself instead of just from the paint info.
        PaintInfo paintInfo(context, fragment.dirtyBackgroundRect().rect(), PaintPhase::BlockBackground, paintBehavior, subtreePaintRootForRenderer, nullptr, nullptr, &localPaintingInfo.rootLayer->renderer(), this);
        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
    }
}

void RenderLayer::paintForegroundForFragments(const LayerFragments& layerFragments, GraphicsContext& context, GraphicsContext& contextForTransparencyLayer,
    const LayoutRect& transparencyPaintDirtyRect, bool haveTransparency, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> paintBehavior,
    RenderObject* subtreePaintRootForRenderer)
{
    // Begin transparency if we have something to paint.
    if (haveTransparency) {
        for (const auto& fragment : layerFragments) {
            if (fragment.shouldPaintContent && !fragment.dirtyForegroundRect().isEmpty()) {
                beginTransparencyLayers(contextForTransparencyLayer, localPaintingInfo, transparencyPaintDirtyRect);
                break;
            }
        }
    }

    OptionSet<PaintBehavior> localPaintBehavior;
    if (localPaintingInfo.paintBehavior & PaintBehavior::ForceBlackText)
        localPaintBehavior = PaintBehavior::ForceBlackText;
    else if (localPaintingInfo.paintBehavior & PaintBehavior::ForceWhiteText)
        localPaintBehavior = PaintBehavior::ForceWhiteText;
    else
        localPaintBehavior = paintBehavior;

    // FIXME: It's unclear if this flag copying is necessary.
    static constexpr OptionSet flagsToCopy {
        PaintBehavior::ExcludeSelection,
        PaintBehavior::Snapshotting,
        PaintBehavior::DefaultAsynchronousImageDecode,
        PaintBehavior::CompositedOverflowScrollContent,
        PaintBehavior::ForceSynchronousImageDecode,
        PaintBehavior::ExcludeReplacedContentExceptForIFrames,
        PaintBehavior::ExcludeText,
        PaintBehavior::FixedAndStickyLayersOnly,
        PaintBehavior::DontShowVisitedLinks,
        PaintBehavior::DrawsHDRContent,
    };
    localPaintBehavior.add(localPaintingInfo.paintBehavior & flagsToCopy);

    GraphicsContextStateSaver stateSaver(context, false);
    RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

    // Optimize clipping for the single fragment case.
    bool shouldClip = layerFragments.size() == 1 && layerFragments[0].shouldPaintContent && !layerFragments[0].dirtyForegroundRect().isEmpty();
    if (shouldClip)
        clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, localPaintBehavior, layerFragments[0].dirtyForegroundRect());

    // We have to loop through every fragment multiple times, since we have to repaint in each specific phase in order for
    // interleaving of the fragments to work properly.
    bool selectionOnly = localPaintingInfo.paintBehavior.contains(PaintBehavior::SelectionOnly);
    bool selectionAndBackgroundsOnly = localPaintingInfo.paintBehavior.contains(PaintBehavior::SelectionAndBackgroundsOnly);

    if (m_svgData && paintForegroundForFragmentsForSVG(layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer))
        return;

    if (!selectionOnly)
        paintForegroundForFragmentsWithPhase(PaintPhase::ChildBlockBackgrounds, layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer);

    if (selectionOnly || selectionAndBackgroundsOnly)
        paintForegroundForFragmentsWithPhase(PaintPhase::Selection, layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer);
    else {
        paintForegroundForFragmentsWithPhase(PaintPhase::Float, layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer);
        paintForegroundForFragmentsWithPhase(PaintPhase::Foreground, layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer);
        paintForegroundForFragmentsWithPhase(PaintPhase::ChildOutlines, layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer);
    }
}

void RenderLayer::paintForegroundForFragmentsWithPhase(PaintPhase phase, const LayerFragments& layerFragments, GraphicsContext& context,
    const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRootForRenderer)
{
    bool shouldClip = layerFragments.size() > 1;

    for (const auto& fragment : layerFragments) {
        if (!fragment.shouldPaintContent || fragment.dirtyForegroundRect().isEmpty())
            continue;

        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

        if (shouldClip)
            clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, paintBehavior, fragment.dirtyForegroundRect());

        PaintInfo paintInfo(context, fragment.dirtyForegroundRect().rect(), phase, paintBehavior, subtreePaintRootForRenderer, nullptr, nullptr, &localPaintingInfo.rootLayer->renderer(), this, localPaintingInfo.requireSecurityOriginAccessForWidgets);
        if (phase == PaintPhase::Foreground)
            paintInfo.overlapTestRequests = localPaintingInfo.overlapTestRequests;
        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
    }
}

void RenderLayer::paintOutlineForFragments(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo,
    OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRootForRenderer)
{
    for (const auto& fragment : layerFragments) {
        if (fragment.dirtyBackgroundRect().isEmpty())
            continue;

        // Paint our own outline
        PaintInfo paintInfo(context, fragment.dirtyBackgroundRect().rect(), PaintPhase::SelfOutline, paintBehavior, subtreePaintRootForRenderer, nullptr, nullptr, &localPaintingInfo.rootLayer->renderer(), this);

        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

        clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, paintBehavior, fragment.dirtyBackgroundRect(), DoNotIncludeSelfForBorderRadius);
        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
    }
}

void RenderLayer::paintMaskForFragments(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo,
    OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRootForRenderer)
{
    for (const auto& fragment : layerFragments) {
        if (!fragment.shouldPaintContent)
            continue;

        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

        clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, paintBehavior, fragment.dirtyBackgroundRect(), DoNotIncludeSelfForBorderRadius); // Mask painting will handle clipping to self.

        // Paint the mask.
        // FIXME: Eventually we will collect the region from the fragment itself instead of just from the paint info.
        PaintInfo paintInfo(context, fragment.dirtyBackgroundRect().rect(), PaintPhase::Mask, paintBehavior, subtreePaintRootForRenderer, nullptr, nullptr, &localPaintingInfo.rootLayer->renderer(), this);
        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
    }
}

void RenderLayer::paintChildClippingMaskForFragments(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRootForRenderer)
{
    for (const auto& fragment : layerFragments) {
        if (!fragment.shouldPaintContent)
            continue;

        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

        clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, paintBehavior, fragment.dirtyForegroundRect(), IncludeSelfForBorderRadius); // Child clipping mask painting will handle clipping to self.

        // Paint the clipped mask.
        PaintInfo paintInfo(context, fragment.dirtyBackgroundRect().rect(), PaintPhase::ClippingMask, paintBehavior, subtreePaintRootForRenderer, nullptr, nullptr, &localPaintingInfo.rootLayer->renderer(), this);
        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
    }
}

void RenderLayer::paintOverflowControlsForFragments(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo)
{
    ASSERT(m_scrollableArea);

    for (const auto& fragment : layerFragments) {
        if (fragment.dirtyBackgroundRect().isEmpty())
            continue;

        GraphicsContextStateSaver stateSaver(context, false);
        RegionContextStateSaver regionContextStateSaver(localPaintingInfo.regionContext);

        clipToRect(context, stateSaver, regionContextStateSaver, localPaintingInfo, { }, fragment.dirtyBackgroundRect());
        m_scrollableArea->paintOverflowControls(context, localPaintingInfo.paintBehavior, roundedIntPoint(paintOffsetForRenderer(fragment, localPaintingInfo)), snappedIntRect(fragment.dirtyBackgroundRect().rect()), true);
    }
}

void RenderLayer::collectEventRegionForFragments(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> paintBehavior)
{
    ASSERT(is<EventRegionContext>(localPaintingInfo.regionContext));
    for (const auto& fragment : layerFragments) {
        PaintInfo paintInfo(context, fragment.dirtyForegroundRect().rect(), PaintPhase::EventRegion, paintBehavior);
        paintInfo.regionContext = localPaintingInfo.regionContext;
        paintInfo.regionContext->pushClip(enclosingIntRect(fragment.dirtyBackgroundRect().rect()));

        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
        paintInfo.regionContext->popClip();
    }
}

void RenderLayer::collectAccessibilityRegionsForFragments(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> paintBehavior)
{
    ASSERT(is<AccessibilityRegionContext>(localPaintingInfo.regionContext));
    for (const auto& fragment : layerFragments) {
        PaintInfo paintInfo(context, fragment.dirtyForegroundRect().rect(), PaintPhase::Accessibility, paintBehavior);
        paintInfo.regionContext = localPaintingInfo.regionContext;
        renderer().paint(paintInfo, paintOffsetForRenderer(fragment, localPaintingInfo));
    }
}

void installFilterPainter(); // FilterPainting.cpp

void installRenderLayerPaintFamily(RenderStageServices& services)
{
    installFilterPainter();
    RELEASE_ASSERT(services.installFamily<RenderLayerPaintClient>(adoptRef(*new IntegratedRenderLayerPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
