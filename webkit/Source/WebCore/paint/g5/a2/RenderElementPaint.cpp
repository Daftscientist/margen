/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2005 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2005-2026 Samuel Weinig (sam@webkit.org)
 * Copyright (C) 2005-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2010-2018 Google Inc. All rights reserved.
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


// G5 A2 (paint stage): the paint- and damage-facing half of RenderElement.
//
// The original bodies of paintAsInlineBlock, paintOutline, issueRepaintForOutlineAuto and
// repaintAfterLayoutIfNeeded, moved unchanged out of rendering/RenderElement.cpp, plus the
// RenderLayerModelObject operations that reach a layer backing, the compositor or a
// PaintInfo. The lower classes reach them only through RenderElementPaintClient. The layer
// backing and the compositor are reached through the tree's compositing client
// (PaintCompositingClient; integrated bodies in paint/compose/IntegratedCompositing.cpp).

#include "config.h"
#include "StyleImageRenderer.h"
#include <WebCore/RenderElementStageClients.h>

#include <wtf/ZippedRange.h>
#include "AnchorPositionEvaluator.h"
#include "BorderShape.h"
#include "ContainerNodeInlines.h"
#include "ContentVisibilityDocumentState.h"
#include "DocumentInteraction.h"
#include "LocalFrameViewBase.h"
#include "ElementChildIteratorInlines.h"
#include "ElementRareData.h"
#include "HTMLAnchorElement.h"
#include "HTMLBodyElement.h"
#include "HTMLHtmlElement.h"
#include "HTMLImageElement.h"
#include "HTMLNames.h"
#include "HTMLTableCellElement.h"
#include "HTMLTableElement.h"
#include "InlineIteratorLineBox.h"
#include "InlineIteratorTextBox.h"
#include "InlineWalker.h"
#include "LayoutElementBox.h"
#include "LayoutIntegrationLineLayout.h"
#include "LocalFrameViewLayoutContext.h"
#include "Logging.h"
#include "OutlinePainter.h"
#include "PathUtilities.h"
#include "ReferencedSVGResources.h"
#include "RenderBlock.h"
#include <WebCore/PaintCompositingClient.h>
#include "RenderBlockFlowInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderCounter.h"
#include "RenderDeprecatedFlexibleBox.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentContainer.h"
#include "RenderFragmentedFlow.h"
#include "RenderGeometryMap.h"
#include "RenderGrid.h"
#include "RenderImage.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayerInlines.h"
#include "RenderLayerSVGAdditionsInlines.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLineBreak.h"
#include "RenderListItem.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderSVGResourceContainer.h"
#include "RenderSVGViewportContainer.h"
#include "RenderTableCaption.h"
#include "RenderTableCell.h"
#include "RenderTableCol.h"
#include "RenderTableRow.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "RenderTreeBuilder.h"
#include "RenderTreeBuilderRuby.h"
#include "RenderView.h"
#include "ResolvedStyle.h"
#include "StyleEnvironment.h"
#include "SVGElementTypeHelpers.h"
#include "SVGLengthContext.h"
#include "SVGRenderSupport.h"
#include "SVGSVGElement.h"
#include "ScrollAnchoringController.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleDifference.h"
#include "StylePendingResources.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleResolver.h"
#include "StyleScope.h"
#include "Styleable.h"
#include "TextAutoSizing.h"
#include "ViewTransition.h"
#include "VisibleSelection.h"
#include <wtf/MathExtras.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/TextStream.h>
#if ENABLE(CONTENT_CHANGE_OBSERVER)
#include "ContentChangeObserver.h"
#endif
#include "BlendingKeyframes.h"
#include "RenderSVGResourceClipper.h"
#include "RenderSVGResourceMasker.h"
#include <wtf/RefCounted.h>

namespace WebCore {

static RenderElementPaintCounters& paintCounters()
{
    static RenderElementPaintCounters counters;
    return counters;
}
RenderElementPaintCounters renderElementPaintCounters() { return paintCounters(); }

template<typename FillLayers> static bool mustRepaintFillLayers(const RenderElement& renderer, const FillLayers& layers)
{
    // Nobody will use multiple layers without wanting fancy positioning.
    if (layers.usedLength() > 1)
        return true;

    auto& layer = layers.usedFirst();

    // Make sure we have a valid image.
    RefPtr image = layer.image().tryStyleImage();
    if (!image || !StyleCompose::StyleImageRenderer(*image).canRender(&renderer, renderer.style().usedZoom()))
        return false;

    if (!layer.positionX().isKnownZero() || !layer.positionY().isKnownZero())
        return true;

    return WTF::switchOn(layer.size(),
        [](const CSS::Keyword::Contain&) {
            return true;
        },
        [](const CSS::Keyword::Cover&) {
            return true;
        },
        [&](const Style::BackgroundSize::LengthSize& size) {
            if (size.width().isPercentOrCalculated() || size.height().isPercentOrCalculated())
                return true;
            // If the image has neither an intrinsic width nor an intrinsic height, its size is determined as for 'contain'.
            if ((size.width().isAuto() || size.height().isAuto()) && image->isGeneratedImage())
                return true;
            return false;
        }
    );
}

static inline void paintPhase(RenderElement& element, PaintPhase phase, PaintInfo& paintInfo, const LayoutPoint& childPoint)
{
    paintInfo.phase = phase;
    element.paint(paintInfo, childPoint);
}

void RenderElement::paintAsInlineBlockImplementation(PaintInfo& paintInfo, const LayoutPoint& childPoint)
{
    // Paint all phases atomically, as though the element established its own stacking context.
    // (See Appendix E.2, section 6.4 on inline block/table/replaced elements in the CSS2.1 specification.)
    // This is also used by other elements (e.g. flex items and grid items).
    PaintPhase paintPhaseToUse = isExcludedAndPlacedInBorder() ? paintInfo.phase : PaintPhase::Foreground;
    if (paintInfo.phase == PaintPhase::Selection || paintInfo.phase == PaintPhase::EventRegion || paintInfo.phase == PaintPhase::TextClip || paintInfo.phase == PaintPhase::Accessibility)
        paint(paintInfo, childPoint);
    else if (paintInfo.phase == paintPhaseToUse) {
        paintPhase(*this, PaintPhase::BlockBackground, paintInfo, childPoint);
        paintPhase(*this, PaintPhase::ChildBlockBackgrounds, paintInfo, childPoint);
        paintPhase(*this, PaintPhase::Float, paintInfo, childPoint);
        paintPhase(*this, PaintPhase::Foreground, paintInfo, childPoint);
        paintPhase(*this, PaintPhase::Outline, paintInfo, childPoint);

        // Reset |paintInfo| to the original phase.
        paintInfo.phase = paintPhaseToUse;
    }
}

void RenderElement::paintOutlineImplementation(PaintInfo& paintInfo, const LayoutRect& paintRect)
{
    if (paintInfo.context().paintingDisabled())
        return;

    if (!hasOutline())
        return;

    OutlinePainter { paintInfo }.paintOutline(*this, paintRect);
}

void RenderElement::issueRepaintForOutlineAutoImplementation(float outlineSize)
{
    auto focusRingRects = OutlinePainter::collectFocusRingRects(*this, LayoutPoint(), containerForRepaint().renderer.get());

    LayoutRect repaintRect;
    for (auto rect : focusRingRects) {
        rect.inflate(outlineSize);
        repaintRect.unite(rect);
    }
    repaintRectangle(repaintRect);
}

bool RenderElement::repaintAfterLayoutIfNeededImplementation(SingleThreadWeakPtr<const RenderLayerModelObject>&& repaintContainer, RequiresFullRepaint requiresFullRepaint, const RenderObject::RepaintRects& oldRects, const RenderObject::RepaintRects& newRects)
{
    if (view().printing())
        return false; // Don't repaint if we're printing.

    auto oldClippedOverflowRect = oldRects.clippedOverflowRect;
    auto newClippedOverflowRect = newRects.clippedOverflowRect;
    bool haveOutlinesBoundsRects = oldRects.outlineBoundsRect && newRects.outlineBoundsRect;

    if (oldClippedOverflowRect.isEmpty() && newClippedOverflowRect.isEmpty())
        return true;

    auto mustFullRepaintOnSizeChange = [&](LayoutRect oldOutlineBounds, LayoutRect newOutlineBounds) {
        if (hasMask() && mustRepaintFillLayers(*this, style().maskLayers()))
            return true;

        if (hasFilter() && !computeFilterOutsets().isZero())
            return true;

        if (style().border().hasBorderRadius()) {
            // If the border radius changed, repaints at style change time will take care of that.
            // This code is attempting to detect whether border-radius constraining based on box size
            // affects the radii, using the outlineBoundsRect as a proxy for the border box.
            auto oldShapeApproximation = BorderShape::shapeForBorderRect(style(), oldOutlineBounds);
            auto newShapeApproximation = BorderShape::shapeForBorderRect(style(), newOutlineBounds);
            if (oldShapeApproximation.radii() != newShapeApproximation.radii())
                return true;
        }

        // If we don't have a background/border/mask, then nothing to do.
        if (!hasVisibleBoxDecorations())
            return false;

        if (mustRepaintFillLayers(*this, style().backgroundLayers()))
            return true;

        // Our fill layers are ok. Let's check border.
        if (style().border().hasBorder() && borderImageIsLoadedAndCanBeRendered())
            return true;

        return false;
    };

    auto fullRepaint = [&]() {
        if (requiresFullRepaint == RequiresFullRepaint::Yes)
            return true;

        if (oldClippedOverflowRect.isEmpty() || newClippedOverflowRect.isEmpty())
            return true;

        if (!oldClippedOverflowRect.intersects(newClippedOverflowRect))
            return true;

        if (!haveOutlinesBoundsRects)
            return false;

        // If our outline bounds rect moved, we have to repaint everything.
        if (oldRects.outlineBoundsRect->location() != newRects.outlineBoundsRect->location())
            return true;

        // If our outline bounds rect resized (as a proxy for a border box resize),
        // we have to repaint if we paint content that scales with the size.
        if (oldRects.outlineBoundsRect->size() != newRects.outlineBoundsRect->size() && mustFullRepaintOnSizeChange(*oldRects.outlineBoundsRect, *newRects.outlineBoundsRect))
            return true;

        return false;
    }();

    if (!repaintContainer)
        repaintContainer = &view();

    if (fullRepaint) {
        if (newClippedOverflowRect.contains(oldClippedOverflowRect))
            repaintUsingContainer(WeakPtr { repaintContainer }, newClippedOverflowRect);
        else if (oldClippedOverflowRect.contains(newClippedOverflowRect))
            repaintUsingContainer(WeakPtr { repaintContainer }, oldClippedOverflowRect);
        else {
            repaintUsingContainer(WeakPtr { repaintContainer }, oldClippedOverflowRect);
            repaintUsingContainer(WeakPtr { repaintContainer }, newClippedOverflowRect);
        }
        return true;
    }

    if (oldRects == newRects)
        return false;

    LayoutUnit deltaLeft = newClippedOverflowRect.x() - oldClippedOverflowRect.x();
    if (deltaLeft > 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(oldClippedOverflowRect.x(), oldClippedOverflowRect.y(), deltaLeft, oldClippedOverflowRect.height()));
    else if (deltaLeft < 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(newClippedOverflowRect.x(), newClippedOverflowRect.y(), -deltaLeft, newClippedOverflowRect.height()));

    LayoutUnit deltaRight = newClippedOverflowRect.maxX() - oldClippedOverflowRect.maxX();
    if (deltaRight > 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(oldClippedOverflowRect.maxX(), newClippedOverflowRect.y(), deltaRight, newClippedOverflowRect.height()));
    else if (deltaRight < 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(newClippedOverflowRect.maxX(), oldClippedOverflowRect.y(), -deltaRight, oldClippedOverflowRect.height()));

    LayoutUnit deltaTop = newClippedOverflowRect.y() - oldClippedOverflowRect.y();
    if (deltaTop > 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(oldClippedOverflowRect.x(), oldClippedOverflowRect.y(), oldClippedOverflowRect.width(), deltaTop));
    else if (deltaTop < 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(newClippedOverflowRect.x(), newClippedOverflowRect.y(), newClippedOverflowRect.width(), -deltaTop));

    LayoutUnit deltaBottom = newClippedOverflowRect.maxY() - oldClippedOverflowRect.maxY();
    if (deltaBottom > 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(newClippedOverflowRect.x(), oldClippedOverflowRect.maxY(), newClippedOverflowRect.width(), deltaBottom));
    else if (deltaBottom < 0)
        repaintUsingContainer(WeakPtr { repaintContainer }, LayoutRect(oldClippedOverflowRect.x(), newClippedOverflowRect.maxY(), oldClippedOverflowRect.width(), -deltaBottom));

    if (!haveOutlinesBoundsRects || *oldRects.outlineBoundsRect == *newRects.outlineBoundsRect)
        return false;

    auto oldOutlineBoundsRect = *oldRects.outlineBoundsRect;
    auto newOutlineBoundsRect = *newRects.outlineBoundsRect;

    // Repainting the delta of the old and new clipped overflow rects is not sufficient when the box has outlines border and shadows,
    // because a size change has to repaint those areas affected by such decorations.
    // It's not really correct to do math here with oldOutlineBoundsRect/newOutlineBoundsRect and local shadow/radius values, since
    // oldOutlineBoundsRect/newOutlineBoundsRect are in the coordinate space of the repaint container, and have been mapped through ancestor transforms.

    auto deviceScaleFactor = style().deviceScaleFactor();

    CheckedRef outlineStyle = outlineStyleForRepaint();
    auto outlineZoom = outlineStyle->usedZoomForLength();
    auto outlineWidth = LayoutUnit { outlineStyle->usedOutlineSize(outlineZoom, deviceScaleFactor) };

    CheckedRef style = this->style();
    auto zoom = style->usedZoomForLength();

    auto insetShadowExtent = Style::shadowInsetExtent(style->boxShadow(), zoom);
    auto sizeDelta = LayoutSize { absoluteValue(newOutlineBoundsRect.width() - oldOutlineBoundsRect.width()), absoluteValue(newOutlineBoundsRect.height() - oldOutlineBoundsRect.height()) };
    if (sizeDelta.width()) {
        auto [shadowLeft, shadowRight] = Style::shadowHorizontalExtent(style->boxShadow(), zoom);

        auto insetExtent = [&] {
            // Inset "content" is inside the border box (e.g. border, negative outline and box shadow).
            auto borderRightExtent = [&] -> LayoutUnit {
                auto* renderBox = dynamicDowncast<RenderBox>(*this);
                if (!renderBox)
                    return { };
                auto borderBoxWidth = renderBox->borderBoxWidth();
                return std::max({
                    renderBox->borderRight(),
                    Style::evaluate<LayoutUnit>(style->borderTopRightRadius().width(), borderBoxWidth, zoom),
                    Style::evaluate<LayoutUnit>(style->borderBottomRightRadius().width(), borderBoxWidth, zoom),
                });
            };
            auto outlineRightInsetExtent = [&] -> LayoutUnit {
                auto offset = Style::evaluate<LayoutUnit>(outlineStyle->usedOutlineOffset(), outlineZoom);
                return offset < 0 ? -offset : 0_lu;
            };
            auto boxShadowRightInsetExtent = [&] {
                // Turn negative box shadow offset into inset.
                auto inset = std::min(insetShadowExtent.right(), shadowLeft);
                // Clip inset shadow at the clipped overflow rect. We would never paint outside.
                return inset < 0 ? std::min(-inset, std::min(newClippedOverflowRect.width(), oldClippedOverflowRect.width())) : 0_lu;
            };
            // Outline starts at the border box while box shadow starts at the padding box.
            return std::max(outlineRightInsetExtent(), borderRightExtent() + boxShadowRightInsetExtent());
        };
        auto outsetExtent = [&] {
            // Outset "content" is outside of the border box (e.g. regular outline and box shadow).
            return std::max(outlineWidth, shadowRight);
        };
        auto decorationRightExtent = insetExtent() + outsetExtent();
        // Both inset and outset "decorations" are within the "outline and box shadow" box.
        auto decorationLeft = newOutlineBoundsRect.x() + std::min(newOutlineBoundsRect.width(), oldOutlineBoundsRect.width()) - decorationRightExtent;
        auto clippedBoundsRight = std::min(newClippedOverflowRect.maxX(), oldClippedOverflowRect.maxX());
        auto damageExtentWithinClippedOverflow = clippedBoundsRight - decorationLeft;
        if (damageExtentWithinClippedOverflow > 0) {
            damageExtentWithinClippedOverflow = std::min(sizeDelta.width() + decorationRightExtent, damageExtentWithinClippedOverflow);
            auto damagedRect = LayoutRect { decorationLeft, newOutlineBoundsRect.y(), damageExtentWithinClippedOverflow, std::max(newOutlineBoundsRect.height(), oldOutlineBoundsRect.height()) };
            repaintUsingContainer(WeakPtr { repaintContainer }, damagedRect);
        }
    }
    if (sizeDelta.height()) {
        auto [shadowTop, shadowBottom] = Style::shadowVerticalExtent(style->boxShadow(), zoom);

        auto insetExtent = [&] {
            // Inset "content" is inside the border box (e.g. border, negative outline and box shadow).
            auto borderBottomExtent = [&]() -> LayoutUnit {
                auto* renderBox = dynamicDowncast<RenderBox>(*this);
                if (!renderBox)
                    return { };
                auto borderBoxHeight = renderBox->borderBoxHeight();
                return std::max({
                    renderBox->borderBottom(),
                    Style::evaluate<LayoutUnit>(style->borderBottomLeftRadius().height(), borderBoxHeight, zoom),
                    Style::evaluate<LayoutUnit>(style->borderBottomRightRadius().height(), borderBoxHeight, zoom),
                });
            };
            auto outlineBottomInsetExtent = [&] -> LayoutUnit {
                auto offset = Style::evaluate<LayoutUnit>(outlineStyle->usedOutlineOffset(), outlineZoom);
                return offset < 0 ? -offset : 0_lu;
            };
            auto boxShadowBottomInsetExtent = [&]() -> LayoutUnit {
                // Turn negative box shadow offset into inset.
                auto inset = std::min(insetShadowExtent.bottom(), shadowTop);
                // Clip inset shadow at the clipped overflow rect. We would never paint outside.
                return inset < 0 ? std::min(-inset, std::min(newClippedOverflowRect.height(), oldClippedOverflowRect.height())) : 0_lu;
            };
            // Outline starts at the border box while box shadow starts at the padding box.
            return std::max(outlineBottomInsetExtent(), borderBottomExtent() + boxShadowBottomInsetExtent());
        };
        auto outsetExtent = [&] {
            // Outset "content" is outside of the border box (e.g. regular outline and box shadow).
            return std::max(outlineWidth, shadowBottom);
        };
        auto decorationBottomExtent = insetExtent() + outsetExtent();
        // Both inset and outset "decorations" are within the "outline and box shadow" box.
        auto decorationTop = std::min(newOutlineBoundsRect.maxY(), oldOutlineBoundsRect.maxY()) - decorationBottomExtent;
        auto clippedBoundsBottom = std::min(newClippedOverflowRect.maxY(), oldClippedOverflowRect.maxY());
        auto damageExtentWithinClippedOverflow = clippedBoundsBottom - decorationTop;
        if (damageExtentWithinClippedOverflow > 0) {
            damageExtentWithinClippedOverflow = std::min(sizeDelta.height() + decorationBottomExtent, damageExtentWithinClippedOverflow);
            auto damagedRect = LayoutRect { newOutlineBoundsRect.x(), decorationTop, std::max(newOutlineBoundsRect.width(), oldOutlineBoundsRect.width()), damageExtentWithinClippedOverflow };
            repaintUsingContainer(WeakPtr { repaintContainer }, damagedRect);
        }
    }
    return false;
}

class IntegratedRenderElementPaint final : public RenderElementPaintClient, public RefCounted<IntegratedRenderElementPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* element = dynamicDowncast<RenderElement>(renderer))
            element->releaseStageHandles();
    }
    void paintAsInlineBlock(RenderElement& renderer, PaintInfo& paintInfo, const LayoutPoint& childPoint) final
    {
        ++paintCounters().paintAsInlineBlock;
        renderer.paintAsInlineBlockImplementation(paintInfo, childPoint);
    }
    void paintOutline(RenderElement& renderer, PaintInfo& paintInfo, const LayoutRect& paintRect) final
    {
        ++paintCounters().paintOutline;
        renderer.paintOutlineImplementation(paintInfo, paintRect);
    }
    void issueRepaintForOutlineAuto(RenderElement& renderer, float outlineSize) final { renderer.issueRepaintForOutlineAutoImplementation(outlineSize); }
    bool repaintAfterLayoutIfNeeded(RenderElement& renderer, SingleThreadWeakPtr<const RenderLayerModelObject>&& repaintContainer, RequiresFullRepaint requiresFullRepaint, const RenderObject::RepaintRects& oldRects, const RenderObject::RepaintRects& newRects) final
    {
        ++paintCounters().repaintAfterLayout;
        return renderer.repaintAfterLayoutIfNeededImplementation(WTF::move(repaintContainer), requiresFullRepaint, oldRects, newRects);
    }
    // The compositor and the layer backing are reached through the tree's compositing client. Without one,
    // the answers are those of a compositor with accelerated compositing off (PaintCompositingClient.h).
    bool supportsFixedRootBackgroundCompositing(const RenderElement& renderer) final
    {
        auto* compositing = paintCompositingClient(renderer);
        return compositing && compositing->supportsFixedRootBackgroundCompositing(renderer.view());
    }

    // RenderLayerModelObject
    bool startAnimation(RenderLayerModelObject& renderer, double timeOffset, const GraphicsLayerAnimation& animation, const BlendingKeyframes& keyframes) final
    {
        ++paintCounters().layerOperations;
        auto* compositing = paintCompositingClient(renderer);
        return compositing && compositing->startAnimation(renderer, timeOffset, animation, keyframes);
    }
    void animationPaused(RenderLayerModelObject& renderer, double timeOffset, const BlendingKeyframes& keyframes) final
    {
        ++paintCounters().layerOperations;
        if (auto* compositing = paintCompositingClient(renderer))
            compositing->animationPaused(renderer, timeOffset, keyframes);
    }
    void animationFinished(RenderLayerModelObject& renderer, const BlendingKeyframes& keyframes) final
    {
        ++paintCounters().layerOperations;
        if (auto* compositing = paintCompositingClient(renderer))
            compositing->animationFinished(renderer, keyframes);
    }
    void transformRelatedPropertyDidChange(RenderLayerModelObject& renderer) final
    {
        ++paintCounters().layerOperations;
        if (auto* compositing = paintCompositingClient(renderer))
            compositing->transformRelatedPropertyDidChange(renderer);
    }
    void suspendAnimations(RenderLayerModelObject& renderer, MonotonicTime time) final
    {
        ++paintCounters().layerOperations;
        if (auto* compositing = paintCompositingClient(renderer))
            compositing->suspendAnimations(renderer, time);
    }
    bool hasAcceleratedCompositing(const RenderLayerModelObject& renderer) final
    {
        auto* compositing = paintCompositingClient(renderer);
        return compositing && compositing->hasAcceleratedCompositing(renderer.view());
    }
    bool shouldPaintSVGRenderer(const RenderLayerModelObject& renderer, const PaintInfo& paintInfo, OptionSet<PaintPhase> relevantPaintPhases) final
    {
        if (paintInfo.context().paintingDisabled())
            return false;

        if (!relevantPaintPhases.isEmpty() && !relevantPaintPhases.contains(paintInfo.phase))
            return false;

        if (!paintInfo.shouldPaintWithinRoot(renderer))
            return false;

        if (renderer.style().usedVisibility() == Visibility::Hidden || renderer.style().display() == Style::DisplayType::None)
            return false;

        return true;
    }
    void paintSVGClippingMask(const RenderLayerModelObject& renderer, PaintInfo& paintInfo, const FloatRect& objectBoundingBox) final
    {
        ASSERT(paintInfo.phase == PaintPhase::ClippingMask);
        auto& context = paintInfo.context();
        if (!paintInfo.shouldPaintWithinRoot(renderer) || renderer.style().usedVisibility() != Visibility::Visible || context.paintingDisabled())
            return;

        ASSERT(renderer.document().settings().layerBasedSVGEngineEnabled());
        if (auto* referencedClipperRenderer = renderer.svgClipperResourceFromStyle())
            referencedClipperRenderer->applyMaskClipping(paintInfo, renderer, objectBoundingBox);
    }
    void paintSVGMask(const RenderLayerModelObject& renderer, PaintInfo& paintInfo, const LayoutPoint& adjustedPaintOffset) final
    {
        ASSERT(paintInfo.phase == PaintPhase::Mask);
        auto& context = paintInfo.context();
        if (!paintInfo.shouldPaintWithinRoot(renderer) || context.paintingDisabled())
            return;

        ASSERT(renderer.isSVGLayerAwareRenderer());
        if (auto* referencedMaskerRenderer = renderer.svgMaskerResourceFromStyle())
            referencedMaskerRenderer->applyMask(paintInfo, renderer, adjustedPaintOffset);
    }
    void paintSVGEventRegion(RenderLayerModelObject& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final
    {
        ASSERT(paintInfo.phase == PaintPhase::EventRegion);
        if (renderer.style().usedVisibility() == Visibility::Hidden || renderer.objectBoundingBox().isEmpty())
            return;

        auto adjustedPaintOffset = paintOffset + renderer.currentSVGLayoutLocation();
        auto coordinateSystemOriginTranslation = adjustedPaintOffset - renderer.nominalSVGLayoutLocation();
        auto eventRegionBounds = renderer.strokeBoundingBox();
        eventRegionBounds.move(coordinateSystemOriginTranslation);
        paintInfo.eventRegionContext()->unite(FloatRoundedRect(eventRegionBounds), renderer, renderer.style(), false);
    }
};

void installRenderElementPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderElementPaintClient>(adoptRef(*new IntegratedRenderElementPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
