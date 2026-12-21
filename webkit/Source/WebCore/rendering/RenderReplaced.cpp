/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2018 Google Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2011-2012. All rights reserved.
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
 *
 */

#include "config.h"
#include "RenderReplaced.h"

#include "BackgroundPainter.h"
#include "BorderShape.h"
#include "DocumentMarkerController.h"
#include "ElementRuleCollector.h"
#include "FloatRoundedRect.h"
#include "GeometryUtilities.h"
#include "GraphicsContext.h"
#include "HTMLElement.h"
#include "HTMLImageElement.h"
#include "HTMLParserIdioms.h"
#include <WebCore/HighlightRegistry.h>
#include "InlineIteratorBox.h"
#include "InlineIteratorLineBoxInlines.h"
#include "LayoutRepainter.h"
#include "LegacyRenderSVGRoot.h"
#include "LineSelection.h"
#include "PositionedLayoutConstraints.h"
#include "PaintInfoInlines.h"
#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentedFlow.h"
#include "RenderHighlight.h"
#include "RenderImage.h"
#include "RenderLayer.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderSVGRoot.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "RenderedDocumentMarker.h"
#include "SVGResources.h"
#include "SVGResourcesCache.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include "VisiblePosition.h"
#include <WebCore/RenderReplacedStageClients.h>
#include <WebCore/RenderReplacedStageState.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/TypeCasts.h>

#if PLATFORM(COCOA)
#include <wtf/cocoa/RuntimeApplicationChecksCocoa.h>
#endif

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderReplaced);

RenderReplaced::RenderReplaced(Type type, Element& element, Style::ComputedStyle&& style, OptionSet<ReplacedFlag> flags)
    : RenderBox(type, element, WTF::move(style), { }, flags)
    , m_intrinsicSize(cDefaultWidth, cDefaultHeight)
{
    ASSERT(element.isReplaced(&this->style()) || type == Type::Image);
    setBlockLevelReplacedOrAtomicInline(true);
    ASSERT(isRenderReplaced());
}

RenderReplaced::RenderReplaced(Type type, Element& element, Style::ComputedStyle&& style, const LayoutSize& intrinsicSize, OptionSet<ReplacedFlag> flags)
    : RenderBox(type, element, WTF::move(style), { }, flags)
    , m_intrinsicSize(intrinsicSize)
{
    ASSERT(element.isReplaced(&this->style()) || type == Type::Image);
    setBlockLevelReplacedOrAtomicInline(true);
    ASSERT(isRenderReplaced());
}

RenderReplaced::RenderReplaced(Type type, Document& document, Style::ComputedStyle&& style, const LayoutSize& intrinsicSize, OptionSet<ReplacedFlag> flags)
    : RenderBox(type, document, WTF::move(style), { }, flags)
    , m_intrinsicSize(intrinsicSize)
{
    setBlockLevelReplacedOrAtomicInline(true);
    ASSERT(isRenderReplaced());
}

RenderReplaced::~RenderReplaced() = default;

RenderReplacedStageBundle::RenderReplacedStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<RenderReplacedLayoutClient>())
    , paint(services.family<RenderReplacedPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
// Executing a family operation without its service stops explicitly: a required layout or paint
// operation is never replaced by a silent default.
static RenderReplacedStageBundle& renderReplacedStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<RenderReplacedStageBundle>>> bundles;
    static RenderReplacedStageBundle* last = nullptr;
    if (last && last->context.get() == &services)
        return *last;
    last = nullptr;
    bundles->removeAllMatching([](auto& bundle) { return !bundle->context; });
    for (auto& bundle : bundles.get()) {
        if (bundle->context.get() == &services) {
            last = bundle.get();
            return *last;
        }
    }
    bundles->append(makeUnique<RenderReplacedStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

// The lookups take the renderer whose services they resolve (declared in rendering/stage/e/RenderReplacedStageState.h).
// The IfAvailable entries serve the operations a tree without that service can still reach (a style change, say), where
// "no service" has a truthful answer: there was never any layout or painting to update.
RenderReplacedLayoutClient* renderReplacedLayoutClientIfAvailable(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? renderReplacedStageBundle(*services).layout.get() : nullptr;
}

RenderReplacedPaintClient* renderReplacedPaintClientIfAvailable(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? renderReplacedStageBundle(*services).paint.get() : nullptr;
}

RenderReplacedLayoutClient& renderReplacedLayoutClient(const RenderObject& renderer)
{
    auto* client = renderReplacedLayoutClientIfAvailable(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(client, "Replaced renderer layout capability is unavailable");
    return *client;
}

RenderReplacedPaintClient& renderReplacedPaintClient(const RenderObject& renderer)
{
    auto* client = renderReplacedPaintClientIfAvailable(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(client, "Replaced renderer paint capability is unavailable");
    return *client;
}

// Forwarding members (G5 E): the original signatures stay here (vtable slots and every caller outside
// the halves). The bodies are RenderReplaced::<name>Implementation in layout/algorithms/g5/e/ and
// paint/g5/e/, reached through the typed families (rendering/stage/e/RenderReplacedStageClients.h).

void RenderReplaced::layout()
{
    renderReplacedLayoutClient(*this).layout(*this);
}

void RenderReplaced::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderReplacedPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

std::optional<double> RenderReplaced::preferredAspectRatio() const
{
    return renderReplacedLayoutClient(*this).preferredAspectRatio(*this);
}

FloatSize RenderReplaced::preferredAspectRatioAsSize() const
{
    return renderReplacedLayoutClient(*this).preferredAspectRatioAsSize(*this);
}

LayoutUnit RenderReplaced::computeReplacedLogicalWidth(IsComputingIntrinsicSize isComputingIntrinsicSize) const
{
    return renderReplacedLayoutClient(*this).computeReplacedLogicalWidth(*this, isComputingIntrinsicSize);
}

LayoutUnit RenderReplaced::computeReplacedLogicalHeight(std::optional<LayoutUnit> estimatedUsedWidth) const
{
    return renderReplacedLayoutClient(*this).computeReplacedLogicalHeight(*this, estimatedUsedWidth);
}

std::pair<LayoutUnit, LayoutUnit> RenderReplaced::computeIntrinsicLogicalWidths() const
{
    return renderReplacedLayoutClient(*this).computeIntrinsicLogicalWidths(*this);
}

std::pair<LayoutUnit, LayoutUnit> RenderReplaced::computeIntrinsicKeywordLogicalWidths() const
{
    return renderReplacedLayoutClient(*this).computeIntrinsicKeywordLogicalWidths(*this);
}

void RenderReplaced::computeIntrinsicLogicalWidthContributions()
{
    renderReplacedLayoutClient(*this).computeIntrinsicLogicalWidthContributions(*this);
}

void RenderReplaced::layoutShadowContent(const LayoutSize& oldSize)
{
    renderReplacedLayoutClient(*this).layoutShadowContent(*this, oldSize);
}

bool RenderReplaced::shouldRespectZeroIntrinsicWidth() const
{
    // Per CSSWG resolution, 0px intrinsic width should be respected for SVG
    // items and coerce the intrinsic height to 0px as well. Note that this is
    // not the case for 0px intrinsic height SVGs or for other RenderReplaced items.
    return false;
}

void RenderReplaced::willBeDestroyed()
{
    if (!renderTreeBeingDestroyed() && parent())
        parent()->dirtyLineFromChangedChild();

    RenderBox::willBeDestroyed();
}

void RenderReplaced::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderBox::styleDidChange(diff, oldStyle);
    auto previousUsedZoom = oldStyle ? oldStyle->usedZoom() : Style::evaluate<float>(Style::ComputedStyle::initialZoom());
    if (previousUsedZoom != style().usedZoom())
        intrinsicSizeChanged();
    // object-view-box affects the element's natural size, so layout is needed when
    // dimensions are auto. With explicit sizing, a repaint suffices (see StyleDifference.cpp).
    if (oldStyle && style().objectViewBox() != oldStyle->objectViewBox()) {
        auto& s = style();
        if (s.logicalWidth().isAuto() || s.logicalHeight().isAuto()
            || s.logicalMinWidth().isAuto() || s.logicalMinHeight().isAuto())
            setNeedsLayout();
    }
}

void RenderReplaced::intrinsicSizeChanged()
{
    int scaledWidth = static_cast<int>(cDefaultWidth * style().usedZoom());
    int scaledHeight = static_cast<int>(cDefaultHeight * style().usedZoom());
    m_intrinsicSize = IntSize(scaledWidth, scaledHeight);
    setNeedsLayoutAndInvalidateContentLogicalWidths();
}

bool RenderReplaced::shouldDrawSelectionTint() const
{
    return selectionState() != HighlightState::None && !protect(document())->printing();
}

bool RenderReplaced::setNeedsLayoutIfNeededAfterIntrinsicSizeChange()
{
    invalidateContentLogicalWidths();

    // If the actual area occupied by the image has changed and it is not constrained by style then a layout is required.
    bool imageSizeIsConstrained = style().logicalWidth().isSpecified() && style().logicalHeight().isSpecified()
        && !style().logicalMinWidth().isIntrinsic() && !style().logicalMaxWidth().isIntrinsic()
        && !style().logicalMinHeight().isIntrinsic() && !style().logicalMaxHeight().isIntrinsic()
        && !hasAutoHeightOrContainingBlockWithAutoHeight(UpdatePercentageHeightDescendants::No);

    // FIXME: We only need to recompute the containing block's preferred size
    // if the containing block's size depends on the image's size (i.e., the container uses shrink-to-fit sizing).
    // There's no easy way to detect that shrink-to-fit is needed, always force a layout.
    bool containingBlockNeedsToRecomputePreferredSize =
        style().logicalWidth().isPercentOrCalculated()
        || style().logicalMaxWidth().isPercentOrCalculated()
        || style().logicalMinWidth().isPercentOrCalculated();

    // Flex and grid layout use the intrinsic image width/height even if width/height are specified.
    if (!imageSizeIsConstrained || containingBlockNeedsToRecomputePreferredSize || isFlexItem() || isGridItem()) {
        setNeedsLayout();
        return true;
    }

    return false;
}

std::optional<FloatRect> RenderReplaced::resolvedObjectViewBox(const FloatSize& physicalIntrinsicSize) const
{
    auto viewBox = style().objectViewBox().tryRect();
    if (!viewBox)
        return std::nullopt;

    auto zoom = style().usedZoomForLength();
    auto insets = RectEdges<float> {
        Style::evaluate<float>(viewBox->parameters.insets.top(), physicalIntrinsicSize.height(), zoom),
        Style::evaluate<float>(viewBox->parameters.insets.right(), physicalIntrinsicSize.width(), zoom),
        Style::evaluate<float>(viewBox->parameters.insets.bottom(), physicalIntrinsicSize.height(), zoom),
        Style::evaluate<float>(viewBox->parameters.insets.left(), physicalIntrinsicSize.width(), zoom),
    };

    auto width = physicalIntrinsicSize.width() - insets.left() - insets.right();
    auto height = physicalIntrinsicSize.height() - insets.top() - insets.bottom();

    if (width <= 0 || height <= 0)
        return std::nullopt;

    FloatRect viewBoxRect { insets.left(), insets.top(), width, height };
    if (viewBoxRect == FloatRect { { }, physicalIntrinsicSize })
        return std::nullopt;

    return viewBoxRect;
}

bool RenderReplaced::objectViewBoxIsContainedWithinNaturalSize() const
{
    if (style().objectViewBox().isNone())
        return true;

    auto viewBox = resolvedObjectViewBox(FloatSize(intrinsicSize()));
    if (!viewBox)
        return true;

    return FloatRect({ }, FloatSize(intrinsicSize())).contains(*viewBox);
}

LayoutRect RenderReplaced::computePaintRectForObjectViewBox(const LayoutRect& destRect) const
{
    if (!style().objectViewBox().isNone()) {
        if (auto viewBox = resolvedObjectViewBox(FloatSize(intrinsicSize())))
            return LayoutRect(fullRectFromSubrectAndSize(FloatSize(intrinsicSize()), *viewBox, FloatRect(destRect)));
    }
    return destRect;
}

LayoutRect RenderReplaced::replacedContentRect(const LayoutSize& intrinsicSize) const
{
    LayoutRect contentRect = contentBoxRect();
    if (intrinsicSize.isEmpty())
        return contentRect;

    LayoutSize effectiveIntrinsicSize = intrinsicSize;
    if (!style().objectViewBox().isNone()) {
        if (auto viewBox = resolvedObjectViewBox(FloatSize(intrinsicSize)))
            effectiveIntrinsicSize = LayoutSize(viewBox->size());
    }

    auto objectFit = style().objectFit();

    LayoutRect finalRect = contentRect;
    switch (objectFit) {
    case ObjectFit::Contain:
    case ObjectFit::ScaleDown:
    case ObjectFit::Cover:
        finalRect.setSize(finalRect.size().fitToAspectRatio(effectiveIntrinsicSize, objectFit == ObjectFit::Cover ? AspectRatioFitGrow : AspectRatioFitShrink));
        if (objectFit != ObjectFit::ScaleDown || finalRect.width() <= effectiveIntrinsicSize.width())
            break;
        [[fallthrough]];
    case ObjectFit::None:
        finalRect.setSize(effectiveIntrinsicSize);
        break;
    case ObjectFit::Fill:
        break;
    }

    auto& objectPosition = style().objectPosition();
    auto zoom = style().usedZoomForLength();

    auto xOffset = Style::evaluate<LayoutUnit>(objectPosition.x, contentRect.width() - finalRect.width(), zoom);
    auto yOffset = Style::evaluate<LayoutUnit>(objectPosition.y, contentRect.height() - finalRect.height(), zoom);

    finalRect.move(xOffset, yOffset);

    return finalRect;
}

PositionWithAffinity RenderReplaced::positionForPoint(const LayoutPoint& point, HitTestSource source, const RenderFragmentContainer* fragment)
{
    auto [top, bottom] = [&]() -> std::pair<float, float> {
        if (auto run = InlineIterator::boxFor(*this)) {
            auto lineBox = run->lineBox();
            auto lineContentTop = LayoutUnit { std::min(previousLineBoxContentBottomOrBorderAndPadding(*lineBox), lineBox->contentLogicalTop()) };
            return std::make_pair(lineContentTop, LineSelection::logicalBottom(*lineBox));
        }
        return std::make_pair(logicalTop(), logicalBottom());
    }();

    LayoutUnit blockDirectionPosition = isHorizontalWritingMode() ? point.y() + y() : point.x() + x();
    LayoutUnit lineDirectionPosition = isHorizontalWritingMode() ? point.x() + x() : point.y() + y();
    
    if (blockDirectionPosition < top)
        return createPositionWithAffinity(caretMinOffset(), Affinity::Downstream); // coordinates are above

    if (blockDirectionPosition >= bottom)
        return createPositionWithAffinity(caretMaxOffset(), Affinity::Downstream); // coordinates are below

    if (element()) {
        if (lineDirectionPosition <= logicalLeft() + (logicalWidth() / 2))
            return createPositionWithAffinity(0, Affinity::Downstream);
        return createPositionWithAffinity(1, Affinity::Downstream);
    }

    return RenderBox::positionForPoint(point, source, fragment);
}

LayoutRect RenderReplaced::selectionRectForRepaint(const RenderLayerModelObject* repaintContainer, bool clipToVisibleContent)
{
    ASSERT(!needsLayout());

    if (!isSelected())
        return LayoutRect();
    
    LayoutRect rect = localSelectionRect();
    if (clipToVisibleContent)
        return computeRectForRepaint(rect, repaintContainer);
    return localToContainerQuad(FloatRect(rect), repaintContainer).enclosingBoundingBox();
}

LayoutRect RenderReplaced::localSelectionRect(bool checkWhetherSelected) const
{
    if (checkWhetherSelected && !isSelected())
        return LayoutRect();

    return LayoutRect(LayoutPoint(), borderBoxSize());
}

bool RenderReplaced::isSelected() const
{
    return isHighlighted(selectionState(), view().selection());
}

bool RenderReplaced::isHighlighted(HighlightState state, const RenderHighlight& rangeData) const
{
    if (state == HighlightState::None)
        return false;
    if (state == HighlightState::Inside)
        return true;

    auto selectionStart = rangeData.startOffset();
    auto selectionEnd = rangeData.endOffset();
    if (state == HighlightState::Start)
        return !selectionStart;

    unsigned end = element()->hasChildNodes() ? element()->countChildNodes() : 1;
    if (state == HighlightState::End)
        return selectionEnd == end;
    if (state == HighlightState::Both)
        return !selectionStart && selectionEnd == end;
    ASSERT_NOT_REACHED();
    return false;
}

auto RenderReplaced::localRectsForRepaint(RepaintOutlineBounds repaintOutlineBounds) const -> RepaintRects
{
    if (isInsideEntirelyHiddenLayer())
        return { };

    // The selectionRect can project outside of the overflowRect, so take their union
    // for repainting to avoid selection painting glitches.
    auto overflowRect = unionRect(localSelectionRect(false), visualOverflowRect());

    // FIXME: layoutDelta needs to be applied in parts before/after transforms and
    // repaint containers. https://bugs.webkit.org/show_bug.cgi?id=23308
    overflowRect.move(view().frameView().layoutContext().layoutDelta());

    auto rects = RepaintRects { overflowRect };
    if (repaintOutlineBounds == RepaintOutlineBounds::Yes)
        rects.outlineBoundsRect = localOutlineBoundsRepaintRect();

    return rects;
}

bool RenderReplaced::isContentLikelyVisibleInViewport()
{
    if (!isVisibleIgnoringGeometry())
        return false;

    CheckedRef frameView = view().frameView();
    auto visibleRect = LayoutRect(frameView->windowToContents(frameView->windowClipRect()));
    auto contentRect = computeRectForRepaint(replacedContentRect(), nullptr);

    // Content rectangle may be empty because it is intrinsically sized and the content has not loaded yet.
    if (contentRect.isEmpty() && (style().logicalWidth().isAuto() || style().logicalHeight().isAuto()))
        return visibleRect.contains(contentRect.location());

    return visibleRect.intersects(contentRect);
}

bool RenderReplaced::shouldInvalidateContentWidths() const
{
    // If the height is a percentage and the width is auto, then the containingBlocks's height changing can cause this node to change it's preferred width because it maintains aspect ratio.
    return (hasRelativeLogicalHeight() || (isGridItem() && hasStretchedLogicalHeight())) && style().logicalWidth().isAuto();
}

LayoutSize RenderReplaced::intrinsicSize() const
{
    if (!view().frameView().layoutContext().isInRenderTreeLayout()) {
        // 'contain' removes the natural aspect ratio / width / height only for the purposes of sizing and layout of the box.
        return m_intrinsicSize;
    }

    auto size = m_intrinsicSize;
    auto zoomValue = style().usedZoom();
    if (isHorizontalWritingMode() ? shouldApplySizeOrInlineSizeContainment() : shouldApplySizeContainment())
        size.setWidth(explicitIntrinsicInnerWidth().value_or(0_lu) * zoomValue);
    if (isHorizontalWritingMode() ? shouldApplySizeContainment() : shouldApplySizeOrInlineSizeContainment())
        size.setHeight(explicitIntrinsicInnerHeight().value_or(0_lu) * zoomValue);
    return size;
}

}
