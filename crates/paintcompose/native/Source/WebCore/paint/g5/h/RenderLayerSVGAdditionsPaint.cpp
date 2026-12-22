/*
 * Copyright (C) 2026 Igalia S.L.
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
 */


// RenderLayer's SVG paint members (G5 H, paint half): the resource layers of clip paths, masks, markers
// and patterns, and the paint-order walk of SVG children in DOM order with their transform scopes. These
// are RenderLayer member definitions moved here unchanged from rendering/RenderLayerSVGAdditions.cpp,
// which keeps the SVG layer state, the DOM-order child lists and SVG hit testing.
// RenderLayer::paintResourceLayerForSVGImplementation is reached through IntegratedRenderLayerPaint
// (RenderLayerPaint.cpp); the others are called only by the paint half.

#include "config.h"
#include "RenderLayer.h"

#include "CSSFilterRenderer.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "PaintInfo.h"
#include "ReferencedSVGResources.h"
#include "RenderAncestorIterator.h"
#include "RenderBoxInlines.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderIterator.h"
#include "RenderLayerBacking.h"
#include "RenderLayerFilters.h"
#include "RenderLayerInlines.h"
#include "RenderLayerModelObject.h"
#include "RenderLayerSVGAdditionsInlines.h"
#include "RenderObjectInlines.h"
#include "RenderSVGContainer.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGInline.h"
#include "RenderSVGModelObject.h"
#include "RenderSVGModelObjectInlines.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceContainer.h"
#include "RenderSVGRoot.h"
#include "RenderSVGText.h"
#include "RenderSVGViewportContainer.h"
#include "SVGFilterElement.h"
#include "SVGRenderSupport.h"
#include "Settings.h"
#include "StyleTransformResolver.h"
#include "TransformPaintScope.h"
#include "TransformationMatrix.h"
#include <WebCore/RenderLayerStageClients.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

void RenderLayer::paintResourceLayerForSVGImplementation(GraphicsContext& context, const AffineTransform& layerContentTransform)
{
    ASSERT(m_svgData);
    ASSERT(renderer().document().settings().layerBasedSVGEngineEnabled());

    bool wasPaintingSVGResourceLayer = m_svgData->isPaintingResourceLayer;
    m_svgData->isPaintingResourceLayer = true;
    context.concatCTM(layerContentTransform);

    auto localPaintDirtyRect = LayoutRect::infiniteRect();

    LayerPaintingInfo paintingInfo(this, localPaintDirtyRect, PaintBehavior::Normal, LayoutSize());

    OptionSet<PaintLayerFlag> flags { PaintLayerFlag::TemporaryClipRects };
    if (!renderer().hasNonVisibleOverflow())
        flags.add({ PaintLayerFlag::PaintingOverflowContents, PaintLayerFlag::PaintingOverflowContentsRoot });

    paintLayer(context, paintingInfo, flags);

    m_svgData->isPaintingResourceLayer = wasPaintingSVGResourceLayer;
}

bool RenderLayer::setupClipPathIfNeededForSVG(OptionSet<PaintLayerFlag>& paintFlags)
{
    ASSERT(m_svgData);
    ASSERT(renderer().document().settings().layerBasedSVGEngineEnabled());

    // Applying clip-path on <clipPath> enforces us to use mask based clipping, so disable path based clipping.
    // If isPaintingResourceLayerForSVG() is true, this function was invoked via paintResourceLayerForSVG() -- clipping on <clipPath> is already
    // handled in RenderSVGResourceClipper::applyMaskClipping(), so do not set paintSVGClippingMask to true here.
    if (!is<RenderSVGResourceClipper>(m_svgData->enclosingHiddenOrResourceContainer.get()))
        return false;

    paintFlags.set(PaintLayerFlag::PaintingSVGClippingMask, !m_svgData->isPaintingResourceLayer);
    return true;
}

bool RenderLayer::paintForegroundForFragmentsForSVG(const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintBehavior> localPaintBehavior, RenderObject* subtreePaintRootForRenderer)
{
    ASSERT(m_svgData);
    ASSERT(renderer().document().settings().layerBasedSVGEngineEnabled());

    if (!is<RenderSVGModelObject>(renderer()) || is<RenderSVGContainer>(renderer()))
        return false;

    // SVG containers need to propagate paint phases. This could be saved if we remember somewhere if a SVG subtree
    // contains e.g. LegacyRenderSVGForeignObject objects that do need the individual paint phases. For SVG shapes & SVG images
    // we can avoid the multiple paintForegroundForFragmentsWithPhase() calls.
    if (localPaintingInfo.paintBehavior.containsAny({ PaintBehavior::SelectionOnly, PaintBehavior::SelectionAndBackgroundsOnly }))
        return true;

    paintForegroundForFragmentsWithPhase(PaintPhase::Foreground, layerFragments, context, localPaintingInfo, localPaintBehavior, subtreePaintRootForRenderer);
    return true;
}

void RenderLayer::paintNegativeZOrderChildrenForSVG(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags)
{
    ASSERT(m_svgData);

    // foreignObject uses HTML-style z-order painting.
    if (renderer().isRenderSVGForeignObject()) {
        paintList(negativeZOrderLayers(), context, paintingInfo, paintFlags);
        return;
    }

    // SVG: no-op. Negative z-order children are handled in DOM-order painting
    // (paintChildrenInDOMOrderForSVG handles all children including negative z-index).
}

void RenderLayer::paintForegroundChildrenForSVG(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, const LayerPaintingInfo& localPaintingInfo, OptionSet<PaintLayerFlag> paintFlags, const LayerFragments& layerFragments, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRoot, std::optional<WTF::Range<unsigned>> svgPaintOrderItemRange)
{
    ASSERT(m_svgData);

    // foreignObject uses HTML-style z-order painting.
    if (renderer().isRenderSVGForeignObject()) {
        // HTML layers and foreignObject use normal z-order list painting.
        paintList(normalFlowLayers(), context, paintingInfo, paintFlags);
        paintList(positiveZOrderLayers(), context, localPaintingInfo, paintFlags);
        return;
    }

    paintChildrenInDOMOrderForSVG(context, localPaintingInfo, paintFlags, layerFragments, paintBehavior, subtreePaintRoot, svgPaintOrderItemRange);
}

void RenderLayer::paintNonLayerChildForFragmentsForSVG(RenderElement& childRenderer, const LayoutSize& accumulatedAncestorOffset,
    PaintPhase phase, const LayerFragments& layerFragments, GraphicsContext& context, const LayerPaintingInfo& paintingInfo,
    OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRootForRenderer, const LayoutPoint& containerBaseOffset, bool isSVGRoot, bool sharedClipApplied)
{
    LayoutPoint svgRootScrollAdjustment;
    if (isSVGRoot)
        svgRootScrollAdjustment = LayoutPoint(-downcast<RenderSVGRoot>(renderer()).scrollPosition());

    // Like collectEventRegionForFragments(), event-region collection runs even for fragments
    // with no visible content (shouldPaintContent false, empty foreground rect).
    bool collectingEventRegion = phase == PaintPhase::EventRegion;
    for (const auto& fragment : layerFragments) {
        if (!collectingEventRegion && (!fragment.shouldPaintContent || fragment.dirtyForegroundRect().isEmpty()))
            continue;

        // Re-clip per shape only when the caller has not already applied a shared clip around the
        // whole child loop (see paintChildrenInDOMOrderForSVG).
        std::optional<GraphicsContextStateSaver> stateSaver;
        std::optional<RegionContextStateSaver> regionContextStateSaver;
        if (!sharedClipApplied) {
            stateSaver.emplace(context, false);
            regionContextStateSaver.emplace(paintingInfo.regionContext);
            clipToRect(context, *stateSaver, *regionContextStateSaver, paintingInfo, paintBehavior, fragment.dirtyForegroundRect());
        }

        PaintInfo paintInfo(context, fragment.dirtyForegroundRect().rect(),
            phase, paintBehavior, subtreePaintRootForRenderer,
            nullptr, nullptr, &paintingInfo.rootLayer->renderer(), this,
            paintingInfo.requireSecurityOriginAccessForWidgets);
        if (collectingEventRegion)
            paintInfo.regionContext = paintingInfo.regionContext;
        if (phase == PaintPhase::Foreground)
            paintInfo.overlapTestRequests = paintingInfo.overlapTestRequests;
        paintInfo.updateSubtreePaintRootForChildren(&renderer());

        auto containerPaintOffset = paintOffsetForRenderer(fragment, paintingInfo);
        auto childPaintOffset = containerBaseOffset.isZero() ? containerPaintOffset : containerPaintOffset + containerBaseOffset;
        if (isSVGRoot)
            childPaintOffset.moveBy(svgRootScrollAdjustment);

        auto finalOffset = childPaintOffset + accumulatedAncestorOffset;
        childRenderer.paint(paintInfo, finalOffset);
    }
}

void RenderLayer::paintChildrenInDOMOrderForSVG(GraphicsContext& context, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags,
    const LayerFragments& layerFragments, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRootForRenderer, std::optional<WTF::Range<unsigned>> svgPaintOrderItemRange)
{
    ASSERT(m_svgData);
    auto& allChildren = childrenInDOMOrderForSVG();
    if (allChildren.isEmpty())
        return;

    bool isSVGRoot = is<RenderSVGRoot>(renderer());
    LayoutPoint containerBaseOffset;
    LayoutPoint layerResourceOffset;

    if (auto* svgModelObject = dynamicDowncast<RenderSVGModelObject>(renderer())) {
        containerBaseOffset = svgModelObject->currentSVGLayoutLocation();
        if (isPaintingResourceLayerForSVG()) {
            layerResourceOffset = svgModelObject->nominalSVGLayoutLocation();
            containerBaseOffset.moveBy(layerResourceOffset);
        }
    } else if (auto* svgRoot = dynamicDowncast<RenderSVGRoot>(renderer()))
        containerBaseOffset = svgRoot->location();

    // When this layer paints as a single paint-order segment (paintIntoLayer passes the range of the
    // GraphicsLayer being painted), walk only that segment's half-open range of the flat list. The
    // rootLayer == this check keeps the range tied to this layer: a child layer paints through its own
    // paintLayer call, which carries no range, so it cannot leak into the child's flat list.
    size_t beginIndex = 0;
    size_t endIndex = allChildren.size();
    if (svgPaintOrderItemRange && paintingInfo.rootLayer == this) {
        ASSERT(svgPaintOrderItemRange->end() <= allChildren.size());
        beginIndex = svgPaintOrderItemRange->begin();
        endIndex = std::min<size_t>(svgPaintOrderItemRange->end(), allChildren.size());
    }

    // Every non-layer child clips the context to the same fragment dirty-foreground rect, one
    // CGContextSaveGState + CGContextClipToRect per shape. With a single paintable fragment and no
    // child owning a layer, apply that clip once and share it across all children. Skip resource
    // layers (marker/mask/pattern), whose content paints in its own coordinate system where this
    // fragment rect is the wrong clip.
    bool hasChildLayers = beginIndex < endIndex && std::ranges::any_of(allChildren.subspan(beginIndex, endIndex - beginIndex), [](auto& child) {
        return !!child.layer.get();
    });
    std::optional<GraphicsContextStateSaver> sharedClipSaver;
    std::optional<RegionContextStateSaver> sharedRegionSaver;
    if (!hasChildLayers && layerFragments.size() == 1 && layerFragments[0].shouldPaintContent && !isPaintingResourceLayerForSVG()) {
        auto dirtyForegroundRect = layerFragments[0].dirtyForegroundRect();
        if (!dirtyForegroundRect.isEmpty()) {
            sharedClipSaver.emplace(context, false);
            sharedRegionSaver.emplace(paintingInfo.regionContext);
            clipToRect(context, *sharedClipSaver, *sharedRegionSaver, paintingInfo, paintBehavior, dirtyForegroundRect);
        }
    }

    for (size_t index = beginIndex; index < endIndex; ++index) {
        auto& childToPaint = allChildren[index];
        if (CheckedPtr childLayer = childToPaint.layer.get()) {
            // Children that own a backing store paint through the compositor and an overlay segment layer
            // paints above them. A composited child that paints into a composited ancestor has no own
            // GraphicsLayer, so it must still paint inline here (see paintsInlineInSVGContainer()).
            if (!childLayer->paintsInlineInSVGContainer() && !paintBehavior.contains(PaintBehavior::FlattenCompositingLayers))
                continue;

            if (isPaintingResourceLayerForSVG() && !layerResourceOffset.isZero()) {
                GraphicsContextStateSaver stateSaver(context);
                context.translate(layerResourceOffset.x(), layerResourceOffset.y());
                childLayer->paintLayer(context, paintingInfo, paintFlags);
            } else
                childLayer->paintLayer(context, paintingInfo, paintFlags);
            continue;
        }

        CheckedPtr childRendererPtr = childToPaint.renderer.get();
        if (!childRendererPtr)
            continue;
        CheckedRef childRenderer = *childRendererPtr;

        // Transformed non-layer children: apply the transform and recursively paint the subtree.
        if (childRenderer->isTransformed()) {
            // When this container is itself a transformed SVG layer (e.g. a layered <use>), its CTM is
            // positioned at its own nominalSVGLayoutLocation (objectBoundingBox top-left). The transform
            // recursion paints the child additively in that CTM, so the child would inherit a spurious
            // shift. Cancel it by folding -nominalCorrection into the child's transform scope (see
            // paintRendererByApplyingTransformForSVG). No-op for SVG root / viewport (nominal == 0) and
            // when not painting as a layer-scope root. Since every transformed container is layered, the
            // only transformed renderers reaching this recursion are leaves and the anonymous outermost
            // viewport container, so no layer descendant ever needs the inverse correction.
            LayoutSize nominalCorrection;
            if (this == paintingInfo.rootLayer && !isPaintingResourceLayerForSVG() && renderer().isSVGLayerAwareRenderer() && !renderer().isRenderSVGRoot())
                nominalCorrection = toLayoutSize(renderer().nominalSVGLayoutLocation());

            for (const auto& fragment : layerFragments) {
                if (!fragment.shouldPaintContent || fragment.dirtyForegroundRect().isEmpty())
                    continue;

                // Re-clip per shape only when no shared clip was applied before the loop (multiple fragments, or child layers present).
                std::optional<GraphicsContextStateSaver> stateSaver;
                std::optional<RegionContextStateSaver> regionContextStateSaver;
                if (!sharedClipSaver) {
                    stateSaver.emplace(context, false);
                    regionContextStateSaver.emplace(paintingInfo.regionContext);
                    clipToRect(context, *stateSaver, *regionContextStateSaver, paintingInfo, paintBehavior, fragment.dirtyForegroundRect());
                }

                // nominalCorrection is applied inside the scope, so TransformPaintScope concatenates it
                // onto the CTM and inverse-maps paintDirtyRect through it together. The leaf
                // visual-overflow cull (RenderSVGShape::paint) then compares the shifted subtree against
                // a matching damage rect, so overhanging leaves survive incremental repaints
                // (svg/W3C-SVG-1.1/animate-elem-80-t.svg).
                paintRendererByApplyingTransformForSVG(context, childRenderer,
                    childToPaint.accumulatedAncestorOffset, paintingInfo, paintFlags,
                    paintBehavior, subtreePaintRootForRenderer, nominalCorrection);
            }
            continue;
        }

        // phasesToPaint only covers normal painting (Foreground/Outline), so drive the
        // EventRegion phase separately for non-layer children when collecting the event region.
        if (paintFlags.contains(PaintLayerFlag::CollectingEventRegion)) {
            paintNonLayerChildForFragmentsForSVG(childRenderer.get(), childToPaint.accumulatedAncestorOffset,
                PaintPhase::EventRegion, layerFragments, context, paintingInfo, paintBehavior, subtreePaintRootForRenderer, containerBaseOffset, isSVGRoot, sharedClipSaver.has_value());
            continue;
        }

        for (auto phase : childToPaint.phasesToPaint) {
            paintNonLayerChildForFragmentsForSVG(childRenderer.get(), childToPaint.accumulatedAncestorOffset,
                phase, layerFragments, context, paintingInfo, paintBehavior, subtreePaintRootForRenderer, containerBaseOffset, isSVGRoot, sharedClipSaver.has_value());
        }
    }
}

void RenderLayer::paintRendererByApplyingTransformForSVG(GraphicsContext& context, CheckedRef<RenderElement> rendererToPaint,
    const LayoutSize& positionOffset, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags,
    OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRoot, const LayoutSize& nominalPreTranslation)
{
    ASSERT(rendererToPaint->isTransformed());
    auto rendererTransform = computeRendererTransformForSVG(rendererToPaint, positionOffset);
    if (!rendererTransform)
        return;

    Ref document = rendererToPaint->document();
    float deviceScaleFactor = document->deviceScaleFactor();

    ASSERT(paintingInfo.subpixelOffset.isZero());
    LayoutSize adjustedSubpixelOffset;

    // Fold the container's nominal pre-translation into the scope transform rather than a separate
    // context.translate, so TransformPaintScope concatenates it onto the CTM and inverse-maps
    // paintDirtyRect through it together, keeping content and the leaf visual-overflow cull in one
    // coordinate space. translateRight post-multiplies, placing the offset in this container's own
    // space, where nominal lives.
    auto scopeTransform = rendererTransform->transform;
    if (!nominalPreTranslation.isZero())
        scopeTransform.translateRight(-nominalPreTranslation.width().toFloat(), -nominalPreTranslation.height().toFloat());

    TransformPaintScope scope(context, paintingInfo, scopeTransform, deviceScaleFactor, adjustedSubpixelOffset);

    auto adjustedPaintFlags = paintFlags;
    adjustedPaintFlags.remove(PaintLayerFlag::PaintingOverflowContents);

    if (rendererToPaint->hasSelfPaintingLayer()) {
        CheckedRef layerModelObject = downcast<RenderLayerModelObject>(rendererToPaint.get());
        CheckedPtr childLayer = layerModelObject->layer();

        LayerPaintingInfo childPaintingInfo(childLayer.get(), scope.transformedPaintingInfo().paintDirtyRect, paintBehavior, LayoutSize());
        childLayer->paintLayer(context, childPaintingInfo, adjustedPaintFlags | PaintLayerFlag::AppliedTransform);
    } else {
        // Non-layer renderer painted directly within the transform scope.
        auto& transformedPaintingInfo = scope.transformedPaintingInfo();
        auto paintInScope = [&](PaintPhase phase, const LayoutPoint& offset) {
            PaintInfo paintInfo(context, transformedPaintingInfo.paintDirtyRect, phase, paintBehavior, subtreePaintRoot,
                nullptr, nullptr, &transformedPaintingInfo.rootLayer->renderer(), this,
                transformedPaintingInfo.requireSecurityOriginAccessForWidgets);
            rendererToPaint->paint(paintInfo, offset);
        };

        // A renderer's own paint() positions content at paintOffset + currentSVGLayoutLocation() - at a
        // transform-scope root we want it at the visual top-left, so pass (nominal - current). This is
        // uniform for shapes, images, text and a container's own outline.
        LayoutPoint selfPaintOffset;
        if (rendererToPaint->isSVGLayerAwareRenderer()) {
            CheckedRef layerModelObject = downcast<RenderLayerModelObject>(rendererToPaint.get());
            selfPaintOffset = layerModelObject->nominalSVGLayoutLocation();
            selfPaintOffset.moveBy(-layerModelObject->currentSVGLayoutLocation());
        }

        if (rendererToPaint->isRenderSVGContainer()) {
            // Children recurse from the container's nominal origin (= selfPaintOffset + current) and
            // re-add their own currentSVGLayoutLocation; the anonymous outermost viewport starts at (0, 0).
            LayoutPoint recursionBase;
            if (auto* viewportContainer = dynamicDowncast<RenderSVGViewportContainer>(rendererToPaint.get()); viewportContainer && viewportContainer->isAnonymous()) {
                // Outermost viewport container: coordinate system starts at (0, 0).
            } else if (auto* svgModel = dynamicDowncast<RenderSVGModelObject>(rendererToPaint.get()))
                recursionBase = svgModel->nominalSVGLayoutLocation();
            paintSubtreeWithinTransformScopeForSVG(context, rendererToPaint.get(), recursionBase, transformedPaintingInfo, adjustedPaintFlags, paintBehavior, subtreePaintRoot);
            paintInScope(PaintPhase::SelfOutline, selfPaintOffset);
        } else {
            paintInScope(PaintPhase::Foreground, selfPaintOffset);
            paintInScope(PaintPhase::Outline, selfPaintOffset);
        }
    }
}

void RenderLayer::paintSubtreeWithinTransformScopeForSVG(GraphicsContext& context, RenderElement& container,
    const LayoutPoint& paintOffset, const LayerPaintingInfo& paintingInfo, OptionSet<PaintLayerFlag> paintFlags,
    OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRoot)
{
    // Apply viewport clipping for nested <svg> elements without layers.
    GraphicsContextStateSaver clipSaver(context, false);
    if (CheckedPtr viewportContainer = dynamicDowncast<RenderSVGViewportContainer>(container)) {
        if (!viewportContainer->hasSelfPaintingLayer() && SVGRenderSupport::isOverflowHidden(*viewportContainer)) {
            clipSaver.save();
            auto clipOffset = viewportContainer->isTransformed() ? LayoutPoint() : paintOffset;
            context.clip(FloatRect(static_cast<const RenderSVGModelObject&>(*viewportContainer).overflowClipRect(clipOffset)));
        }
    }

    Vector<SVGPaintOrderLayerItem> sortedChildren;
    for (CheckedRef child : childrenOfType<RenderElement>(container)) {
        if (child->isRenderSVGHiddenContainer())
            continue;
        if (child->style().display() == Style::DisplayType::None)
            continue;

        if (child->hasSelfPaintingLayer()) {
            CheckedRef layerModelObject = downcast<RenderLayerModelObject>(child.get());
            if (CheckedPtr childLayer = layerModelObject->layer()) {
                sortedChildren.append(SVGPaintOrderLayerItem::makeLayered(child.get(), *childLayer, childLayer->zIndex()));
                continue;
            }
        }
        sortedChildren.append(SVGPaintOrderLayerItem::makeAtomic(child.get(), { }));
    }

    std::stable_sort(sortedChildren.begin(), sortedChildren.end(),
        [](const SVGPaintOrderLayerItem& a, const SVGPaintOrderLayerItem& b) {
            return a.zIndex < b.zIndex;
        });

    for (auto& entry : sortedChildren) {
        CheckedRef child = *entry.renderer;

        if (child->isTransformed()) {
            paintRendererByApplyingTransformForSVG(context, child, toLayoutSize(paintOffset), paintingInfo, paintFlags,
                paintBehavior, subtreePaintRoot);
            continue;
        }

        if (child->hasSelfPaintingLayer()) {
            CheckedRef layerModelObject = downcast<RenderLayerModelObject>(child.get());
            CheckedPtr childLayer = layerModelObject->layer();

            auto adjustedFlags = paintFlags;
            adjustedFlags.remove(PaintLayerFlag::PaintingOverflowContents);

            RenderLayer::LayerPaintingInfo childPaintingInfo(paintingInfo);

            if (isPaintingResourceLayerForSVG() && !paintOffset.isZero()) {
                GraphicsContextStateSaver stateSaver(context);
                context.translate(paintOffset.x(), paintOffset.y());
                childLayer->paintLayer(context, childPaintingInfo, adjustedFlags);
            } else
                childLayer->paintLayer(context, childPaintingInfo, adjustedFlags);
            continue;
        }

        // Non-layer, non-transformed child.
        auto adjustedPaintOffset = paintOffset;
        if (CheckedPtr childSvgModel = dynamicDowncast<RenderSVGModelObject>(child.get()))
            adjustedPaintOffset.moveBy(childSvgModel->currentSVGLayoutLocation());

        if (child->isRenderSVGContainer()) {
            paintSubtreeWithinTransformScopeForSVG(context, child.get(), adjustedPaintOffset, paintingInfo, paintFlags, paintBehavior, subtreePaintRoot);

            PaintInfo outlinePaintInfo(context, paintingInfo.paintDirtyRect, PaintPhase::SelfOutline, paintBehavior, subtreePaintRoot,
                nullptr, nullptr, &paintingInfo.rootLayer->renderer(), this,
                paintingInfo.requireSecurityOriginAccessForWidgets);
            child->paint(outlinePaintInfo, paintOffset);
        } else {
            LayoutRect dirtyRect = paintingInfo.paintDirtyRect;
            PaintInfo paintInfo(context, dirtyRect, PaintPhase::Foreground, paintBehavior, subtreePaintRoot,
                nullptr, nullptr, &paintingInfo.rootLayer->renderer(), this,
                paintingInfo.requireSecurityOriginAccessForWidgets);
            child->paint(paintInfo, paintOffset);

            PaintInfo outlinePaintInfo(paintInfo);
            outlinePaintInfo.phase = PaintPhase::Outline;
            child->paint(outlinePaintInfo, paintOffset);
        }
    }
}

} // namespace WebCore
