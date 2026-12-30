/*
 * Copyright (C) 2019 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

// LineLayout's layout half (G5 modern, L3): building the layout boxes of a block's inline content and
// laying it out with the inline formatting context, intrinsic widths, keeping the lines up to date
// after tree, text and style changes (damage), pagination, overflow, the positions of the renderers on
// the lines and the teardown of all of it. The bodies moved here unchanged from
// layout/integration/inline/LayoutIntegrationLineLayout.cpp, which keeps what is read from the lines
// after a layout. The five members that tree code also calls are the ...Implementation members,
// reached through IntegratedLineLayoutLayout (end of file); the ones only layout code calls keep their
// names.

#include "config.h"
#include "LayoutIntegrationLineLayout.h"

#include "BlockFormattingState.h"
#include "BlockLayoutState.h"
#include "EventRegion.h"
#include "FloatingObjects.h"
#include "FontCascadeInlines.h"
#include "FormattingContextBoxIterator.h"
#include "HitTestLocation.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "InlineContentCache.h"
#include "InlineDisplayBoxInlines.h"
#include "InlineDamage.h"
#include "InlineDisplayLineBuilder.h"
#include "InlineFormattingContext.h"
#include "InlineInvalidation.h"
#include "InlineItemsBuilder.h"
#include "InlineWalker.h"
#include "LayoutBoxGeometry.h"
#include "LayoutIntegrationCoverage.h"
#include "LayoutIntegrationInlineContentBuilder.h"
#include "LayoutIntegrationMarginInfo.h"
#include "LayoutIntegrationPagination.h"
#include "LayoutIntegrationUtils.h"
#include "LayoutTreeBuilder.h"
#include "LineLayoutState.h"
#include "LocalFrameViewBase.h"
#include "LocalFrameViewLayoutContext.h"
#include "PlacedFloats.h"
#include "RenderBlockFlow.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderDescendantIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderInline.h"
#include "RenderLayer.h"
#include "RenderLayoutState.h"
#include "RenderLineBreak.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "SVGTextFragment.h"
#include "ShapeOutsideInfo.h"
#include "StyleComputedValueAdapter.h"
#include <WebCore/LineLayoutStageClients.h>
#include <ranges>
#include <wtf/Assertions.h>
#include <wtf/Range.h>

namespace WebCore {
namespace LayoutIntegration {

enum class TypeOfChangeForInvalidation : uint8_t {
    NodeInsertion,
    NodeRemoval,
    NodeMutation
};
static bool shouldInvalidateLineLayoutAfterChangeFor(const RenderBlockFlow& rootBlockContainer, const RenderObject& renderer, const LineLayout& lineLayout, TypeOfChangeForInvalidation typeOfChange)
{
    auto isSupportedRendererWithChange = [&](auto& renderer) {
        if (is<RenderText>(renderer))
            return true;
        if (!renderer.isInFlow())
            return false;
        if (is<RenderLineBreak>(renderer))
            return true;
        if (auto* renderBox = dynamicDowncast<RenderBox>(renderer); renderBox && renderBox->hasRelativeDimensions())
            return false;
        if (is<RenderReplaced>(renderer))
            return typeOfChange == TypeOfChangeForInvalidation::NodeInsertion;
        if (auto* inlineRenderer = dynamicDowncast<RenderInline>(renderer))
            return typeOfChange == TypeOfChangeForInvalidation::NodeInsertion && !inlineRenderer->firstChild();
        return false;
    };
    if (!isSupportedRendererWithChange(renderer))
        return true;

    auto isSupportedParent = [&] {
        auto* parent = renderer.parent();
        // Content append under existing inline box is not yet supported.
        return is<RenderBlockFlow>(parent) || (is<RenderInline>(parent) && !parent->everHadLayout());
    };
    if (!isSupportedParent())
        return true;
    if (rootBlockContainer.containsFloats())
        return true;

    auto isBidiContent = [&] {
        if (lineLayout.contentNeedsVisualReordering())
            return true;
        if (auto* textRenderer = dynamicDowncast<RenderText>(renderer)) {
            auto hasStrongDirectionalityContent = textRenderer->hasStrongDirectionalityContent();
            if (!hasStrongDirectionalityContent) {
                hasStrongDirectionalityContent = Layout::TextUtil::containsStrongDirectionalityText(textRenderer->text());
                const_cast<RenderText*>(textRenderer)->setHasStrongDirectionalityContent(*hasStrongDirectionalityContent);
            }
            return *hasStrongDirectionalityContent;
        }
        if (auto* renderInline = dynamicDowncast<RenderInline>(renderer)) {
            auto& style = renderInline->style();
            return style.writingMode().isBidiRTL() || (style.rtlOrdering() == Order::Logical && style.unicodeBidi() != UnicodeBidi::Normal);
        }
        return false;
    };
    if (isBidiContent()) {
        // FIXME: InlineItemsBuilder needs some work to support paragraph level bidi handling.
        return true;
    }
    auto hasFirstLetter = [&] {
        // FIXME: RenderTreeUpdater::updateTextRenderer produces odd values for offset/length when first-letter is present webkit.org/b/263343
        if (rootBlockContainer.style().hasPseudoStyle(PseudoElementType::FirstLetter))
            return true;
        if (rootBlockContainer.isAnonymous())
            return rootBlockContainer.containingBlock() && rootBlockContainer.containingBlock()->style().hasPseudoStyle(PseudoElementType::FirstLetter);
        return false;
    };
    if (hasFirstLetter())
        return true;

    if (auto* previousDamage = lineLayout.damage(); previousDamage && (previousDamage->reasons() != Layout::InlineDamage::Reason::Append || !previousDamage->layoutStartPosition())) {
        // Only support subsequent append operations where we managed to invalidate the content for partial layout.
        return true;
    }

    CheckedRef rootBlockContainerStyle = rootBlockContainer.style();
    auto shouldBalance = rootBlockContainerStyle->textWrapMode() == TextWrapMode::Wrap && rootBlockContainerStyle->textWrapStyle() == TextWrapStyle::Balance;
    auto shouldPrettify = rootBlockContainerStyle->textWrapMode() == TextWrapMode::Wrap && rootBlockContainerStyle->textWrapStyle() == TextWrapStyle::Pretty;
    auto hasAutospace = !rootBlockContainerStyle->textAutospace().isNoAutospace();
    if (rootBlockContainer.writingMode().isBidiRTL() || shouldBalance || shouldPrettify || hasAutospace)
        return true;

    auto rootHasNonSupportedRenderer = [&] (bool shouldOnlyCheckForRelativeDimension = false) {
        for (CheckedPtr sibling = rootBlockContainer.firstChild(); sibling; sibling = sibling->nextSibling()) {
            if (auto* inlineBox = dynamicDowncast<RenderInline>(*sibling); inlineBox && !inlineBox->style().textAutospace().isNoAutospace())
                return true;

            auto siblingHasRelativeDimensions = false;
            if (auto* renderBox = dynamicDowncast<RenderBox>(*sibling); renderBox && renderBox->hasRelativeDimensions())
                siblingHasRelativeDimensions = true;

            if (shouldOnlyCheckForRelativeDimension && !siblingHasRelativeDimensions)
                continue;

            if (siblingHasRelativeDimensions || (!isAnyOf<RenderText, RenderLineBreak, RenderReplaced>(*sibling)))
                return true;
        }
        return !canUseForLineLayout(rootBlockContainer);
    };
    switch (typeOfChange) {
    case TypeOfChangeForInvalidation::NodeRemoval:
        return (!renderer.previousSibling() && !renderer.nextSibling()) || rootHasNonSupportedRenderer();
    case TypeOfChangeForInvalidation::NodeInsertion:
        return rootHasNonSupportedRenderer(!renderer.nextSibling());
    case TypeOfChangeForInvalidation::NodeMutation:
        return rootHasNonSupportedRenderer();
    default:
        ASSERT_NOT_REACHED();
        return true;
    }
}

LineLayout::LineLayout(RenderBlockFlow& flow)
    : m_rootLayoutBox(BoxTreeUpdater { flow }.build())
    , m_document(flow.document())
    , m_work(makeUnique<LineLayoutState>(flow.view().layoutState(), rootLayoutBox()))
{
}

void LineLayoutState::tearDown(LineLayout& lineLayout)
{
    lineLayout.tearDownImplementation();
}

LineLayoutState& LineLayout::state()
{
    return static_cast<LineLayoutState&>(*m_work);
}

const LineLayoutState& LineLayout::state() const
{
    return static_cast<const LineLayoutState&>(*m_work);
}

Layout::LayoutState& LineLayout::layoutState()
{
    return *state().layoutState;
}

const Layout::LayoutState& LineLayout::layoutState() const
{
    return *state().layoutState;
}

const Layout::InlineDamage* LineLayout::damage() const
{
    return state().lineDamage.get();
}

void LineLayout::tearDownImplementation()
{
    CheckedRef rootRenderer = flow();
    auto shouldPopulateBreakingPositionCache = [&] {
        auto mayHaveInvalidContent = isDamaged() || !m_inlineContent;
        if (m_document->renderTreeBeingDestroyed() || mayHaveInvalidContent)
            return false;
        return !state().inlineContentCache.inlineItems().isPopulatedFromCache();
    };
    if (shouldPopulateBreakingPositionCache())
        Layout::InlineItemsBuilder::populateBreakingPositionCache(state().inlineContentCache.inlineItems().content(), protect(rootRenderer->document())->securityOrigin());

    auto prepareAndDetachInlineContent = [&] {
        if (!m_inlineContent)
            return;
        for (auto& box : m_inlineContent->displayContent().boxes)
            box.detachLayoutBox();
        m_inlineContent->releaseCaches();
        m_inlineContent->clearFormattingContextRoot();
        rootRenderer->view().frameView().layoutContext().detachInlineContent(WTF::move(m_inlineContent));
    };
    prepareAndDetachInlineContent();
    layoutState().destroyInlineContentCache(rootLayoutBox());
    layoutState().destroyBlockFormattingState(rootLayoutBox());
    state().boxGeometryUpdater.clear();
    state().lineDamage = { };
    m_rootLayoutBox = nullptr;

    BoxTreeUpdater { rootRenderer, *m_document }.tearDown();
}

bool LineLayout::containsImplementation(const RenderElement& renderer) const
{
    if (!renderer.layoutBox())
        return false;
    if (!renderer.layoutBox()->isInFormattingContextEstablishedBy(rootLayoutBox()))
        return false;
    return layoutState().hasBoxGeometry(*renderer.layoutBox());
}

bool LineLayout::canUseFor(const RenderBlockFlow& flow)
{
    return canUseForLineLayout(flow);
}

bool LineLayout::canUseForIntrinsicWidthComputation(const RenderBlockFlow& flow)
{
    return LayoutIntegration::canUseForIntrinsicWidthComputation(flow);
}

bool LineLayout::shouldInvalidateLineLayoutAfterContentChange(const RenderBlockFlow& parent, const RenderObject& rendererWithNewContent, const LineLayout& lineLayout)
{
    return shouldInvalidateLineLayoutAfterChangeFor(parent, rendererWithNewContent, lineLayout, TypeOfChangeForInvalidation::NodeMutation);
}

bool LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(const RenderBlockFlow& parent, const RenderObject& renderer, const LineLayout& lineLayout, bool isRemoval)
{
    return shouldInvalidateLineLayoutAfterChangeFor(parent, renderer, lineLayout, isRemoval ? TypeOfChangeForInvalidation::NodeRemoval : TypeOfChangeForInvalidation::NodeInsertion);
}

void LineLayout::updateFormattingContextGeometries(LayoutUnit availableLogicalWidth)
{
    state().boxGeometryUpdater.setFormattingContextRootGeometry(availableLogicalWidth);
    state().inlineContentConstraints = state().boxGeometryUpdater.formattingContextConstraints(availableLogicalWidth);
    state().boxGeometryUpdater.setFormattingContextContentGeometry(state().inlineContentConstraints->horizontal().logicalWidth, { });
}

void LineLayout::updateStyleImplementation(const RenderObject& renderer)
{
    BoxTreeUpdater::updateStyle(renderer);
}

bool LineLayout::rootStyleWillChangeImplementation(const RenderBlockFlow& root, const Style::ComputedStyle& newStyle)
{
    if (!root.layoutBox() || !root.layoutBox()->isElementBox()) {
        ASSERT_NOT_REACHED();
        return false;
    }
    if (!m_inlineContent)
        return false;

    return Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() }.rootStyleWillChange(downcast<Layout::ElementBox>(*root.layoutBox()), newStyle);
}

bool LineLayout::styleWillChangeImplementation(const RenderElement& renderer, const Style::ComputedStyle& newStyle, Style::Difference diff)
{
    if (!renderer.layoutBox()) {
        ASSERT_NOT_REACHED();
        return false;
    }
    if (!m_inlineContent)
        return false;

    return Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() }.styleWillChange(*renderer.layoutBox(), newStyle, diff);
}

bool LineLayout::boxContentWillChange(const RenderBox& renderer)
{
    if (!m_inlineContent || !renderer.layoutBox())
        return false;

    return Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() }.inlineLevelBoxContentWillChange(*renderer.layoutBox());
}

void LineLayout::updateOverflow()
{
    if (!m_inlineContent)
        return;
    InlineContentBuilder { flow() }.updateLineOverflow(*m_inlineContent);
}

void LineLayout::moveMarginInfoPastLines(RenderBlockFlow::MarginInfo& marginInfo, size_t begin, std::optional<size_t> end) const
{
    // See LineBuilder::layoutInlineContent() and handleAfterSideMargin() in InlineFormattingContext.cpp.
    auto& lines = m_inlineContent->displayContent().lines;
    for (auto index = begin; index < end.value_or(lines.size()); ++index) {
        auto& line = lines[index];
        if (!line.hasContentfulInFlowBox() || line.hasBlockLevelBox())
            continue;
        marginInfo.clearMargin();
        marginInfo.setAtBeforeSideOfBlock(false);
    }
    if (!end && !Layout::InlineDisplayLineBuilder::hasTrailingLineWithBlockContent(lines))
        marginInfo.setCanCollapseMarginAfterWithChildren(false);
}

std::pair<LayoutUnit, LayoutUnit> LineLayout::computeIntrinsicWidthConstraints()
{
    auto parentBlockLayoutState = Layout::BlockLayoutState { state().blockFormattingState.placedFloats(), { } };
    auto inlineFormattingContext = Layout::InlineFormattingContext { rootLayoutBox(), layoutState(), parentBlockLayoutState };
    if (state().lineDamage)
        state().inlineContentCache.resetMinimumMaximumContentSizes();
    // The measurement gives the boxes in the lines a geometry in which a percentage is zero. A block that is only measured, and not laid
    // out again after it (ContentWidthMeasurement), still needs the geometry that its lines were laid out with.
    Vector<std::pair<CheckedRef<const Layout::ElementBox>, Layout::BoxGeometry>> geometriesOfLines;
    if (m_inlineContent && !flow().needsLayout()) {
        for (auto walker = InlineWalker(flow()); !walker.atEnd(); walker.advance()) {
            if (auto* box = dynamicDowncast<Layout::ElementBox>(walker.current()->layoutBox()); box && layoutState().hasBoxGeometry(*box))
                geometriesOfLines.append({ *box, layoutState().geometryForBox(*box) });
        }
    }
    // FIXME: This is where we need to switch between minimum and maximum box geometries.
    // Currently we only support content where min == max.
    state().boxGeometryUpdater.setFormattingContextContentGeometry({ }, Layout::IntrinsicWidthMode::Minimum);
    auto [minimumContentSize, maximumContentSize] = inlineFormattingContext.minimumMaximumContentSize(state().lineDamage.get());
    for (auto& [box, geometry] : geometriesOfLines)
        layoutState().ensureGeometryForBox(box) = geometry;
    return { minimumContentSize, maximumContentSize };
}

// Whether there is anything in flow between the end of this formatting context and the end of the box that clamps. The last line of the clamped content
// only gets a block ellipsis when something is left out after it.
static bool lineClampContainerHasContentAfter(const RenderBlockFlow& rootRenderer)
{
    for (const RenderBox* ancestor = &rootRenderer; ancestor && !ancestor->style().maxLines().tryValue() && ancestor->style().overflowContinue() == OverflowContinue::Normal; ancestor = ancestor->parentBox()) {
        for (auto* sibling = ancestor->nextSibling(); sibling; sibling = sibling->nextSibling()) {
            if (sibling->isInFlow())
                return true;
        }
    }
    return false;
}

static inline std::optional<Layout::BlockLayoutState::LineClamp> lineClamp(const RenderBlockFlow& rootRenderer)
{
    auto& layoutState = *rootRenderer.view().frameView().layoutContext().layoutState();
    if (auto legacyLineClamp = layoutState.legacyLineClamp())
        return Layout::BlockLayoutState::LineClamp { std::max(legacyLineClamp->maximumLineCount - legacyLineClamp->currentLineCount, static_cast<size_t>(0)), false, true };
    if (auto lineClamp = layoutState.lineClamp())
        return Layout::BlockLayoutState::LineClamp { lineClamp->maximumLines, lineClamp->shouldDiscardOverflow, false, lineClampContainerHasContentAfter(rootRenderer) };
    return { };
}

static inline Layout::BlockLayoutState::TextBoxTrim NODELETE textBoxTrim(const RenderBlockFlow& rootRenderer)
{
    auto textBoxTrim = rootRenderer.view().frameView().layoutContext().textBoxTrim();
    if (!textBoxTrim)
        return { };

    auto textBoxTrimForIFC = Layout::BlockLayoutState::TextBoxTrim { };
    auto isLineInverted = rootRenderer.writingMode().isLineInverted();
    if (textBoxTrim->trimFirstFormattedLine)
        textBoxTrimForIFC.add(isLineInverted ? Layout::BlockLayoutState::TextBoxTrimSide::End : Layout::BlockLayoutState::TextBoxTrimSide::Start);

    if (textBoxTrim->lastFormattedLineRoot.get() == &rootRenderer)
        textBoxTrimForIFC.add(isLineInverted ? Layout::BlockLayoutState::TextBoxTrimSide::Start : Layout::BlockLayoutState::TextBoxTrimSide::End);
    return textBoxTrimForIFC;
}

static inline std::optional<Layout::BlockLayoutState::LineGrid> lineGrid(const RenderBlockFlow& rootRenderer)
{
    auto& layoutState = *rootRenderer.view().frameView().layoutContext().layoutState();
    if (CheckedPtr lineGrid = layoutState.lineGrid()) {
        if (lineGrid->writingMode().computedWritingMode() != rootRenderer.writingMode().computedWritingMode())
            return { };

        auto layoutOffset = layoutState.layoutOffset();
        auto lineGridOffset = layoutState.lineGridOffset();
        if (lineGrid->style().writingMode().isVertical()) {
            layoutOffset = layoutOffset.transposedSize();
            lineGridOffset = lineGridOffset.transposedSize();
        }

        auto columnWidth = lineGrid->style().fontCascade().primaryFont().maxCharWidth();
        auto rowHeight = LayoutUnit::fromFloatCeil(lineGrid->style().computedLineHeight());
        auto topRowOffset = lineGrid->borderAndPaddingBefore();

        std::optional<LayoutSize> paginationOrigin;
        auto pageLogicalTop = 0_lu;
        if (layoutState.isPaginated()) {
            paginationOrigin = layoutState.lineGridPaginationOrigin();
            if (lineGrid->writingMode().isVertical())
                paginationOrigin = paginationOrigin->transposedSize();
            pageLogicalTop = rootRenderer.pageLogicalTopForOffset(0_lu);
        }

        return Layout::BlockLayoutState::LineGrid { layoutOffset, lineGridOffset, columnWidth, rowHeight, topRowOffset, lineGrid->style().fontCascade().primaryFont(), paginationOrigin, pageLogicalTop };
    }

    return { };
}

std::optional<LayoutRect> LineLayout::layout(RenderBlockFlow::MarginInfo& marginInfo, ForceFullLayout forcedFullLayout)
{
    if (forcedFullLayout == ForceFullLayout::Yes && state().lineDamage)
        Layout::InlineInvalidation::resetInlineDamage(*state().lineDamage);

    preparePlacedFloats();

    auto isPartialLayout = Layout::InlineInvalidation::mayOnlyNeedPartialLayout(state().lineDamage.get());
    if (!isPartialLayout) {
        // FIXME: Partial layout should not rely on previous inline display content.
        clearInlineContent();
    }

    ASSERT(state().inlineContentConstraints);
    auto intrusiveInitialLetterBottom = [&]() -> std::optional<LayoutUnit> {
        if (auto lowestInitialLetterLogicalBottom = flow().lowestInitialLetterLogicalBottom())
            return { *lowestInitialLetterLogicalBottom - state().inlineContentConstraints->logicalTop() };
        return { };
    };
    auto inlineContentConstraints = [&]() -> Layout::ConstraintsForInlineContent {
        if (!isPartialLayout || !m_inlineContent)
            return *state().inlineContentConstraints;
        auto damagedLineIndex = state().lineDamage->layoutStartPosition()->lineIndex;
        if (!damagedLineIndex)
            return *state().inlineContentConstraints;
        if (damagedLineIndex >= m_inlineContent->displayContent().lines.size()) {
            ASSERT_NOT_REACHED();
            return *state().inlineContentConstraints;
        }
        auto constraintsForInFlowContent = Layout::ConstraintsForInFlowContent { state().inlineContentConstraints->horizontal(), state().lineDamage->layoutStartPosition()->partialContentTop };
        return { constraintsForInFlowContent, state().inlineContentConstraints->visualLeft(), state().inlineContentConstraints->formattingRootBorderBoxSize() };
    };

    auto parentBlockLayoutState = Layout::BlockLayoutState {
        state().blockFormattingState.placedFloats(),
        toMarginState(marginInfo),
        lineClamp(flow()),
        textBoxTrim(flow()),
        flow().style().textBoxEdge(),
        intrusiveInitialLetterBottom(),
        lineGrid(flow())
    };
    auto inlineFormattingContext = Layout::InlineFormattingContext { rootLayoutBox(), layoutState(), parentBlockLayoutState };
    // Temporary, integration only.
    inlineFormattingContext.layoutState().setNestedListMarkerOffsets(state().boxGeometryUpdater.takeNestedListMarkerOffsets());

    auto layoutResult = inlineFormattingContext.layout(inlineContentConstraints(), state().lineDamage.get());

    auto didDiscardContent = layoutResult && layoutResult->didDiscardContent;
    auto repaintRect = constructContent(inlineFormattingContext.layoutState(), WTF::move(layoutResult));

    state().lineDamage = { };

    auto adjustments = adjustContentForPagination(parentBlockLayoutState, isPartialLayout);

    updateRenderTreePositions(adjustments, inlineFormattingContext.layoutState(), didDiscardContent);

    if (state().lineDamage) {
        // Pagination may require another layout pass.
        layout(marginInfo);

        ASSERT(!state().lineDamage);
    }

    marginInfo = toMarginInfo(parentBlockLayoutState.marginState());

    if (!m_inlineContent->hasPaintedInlineLevelBoxes()) {
        // Nothing to repaint. If layout affects painted block level content those issue their own repaints.
        return LayoutRect { };
    }

    return isPartialLayout ? std::optional { LayoutRect { repaintRect } } : std::nullopt;
}

FloatRect LineLayout::constructContent(const Layout::InlineLayoutState& inlineLayoutState, std::unique_ptr<Layout::InlineLayoutResult>&& layoutResult)
{
    auto damagedRect = InlineContentBuilder { flow() }.build(WTF::move(layoutResult), ensureInlineContent(), state().lineDamage.get());

    m_inlineContent->setClearGapBeforeFirstLine(inlineLayoutState.clearGapBeforeFirstLine());
    m_inlineContent->setClearGapAfterLastLine(inlineLayoutState.clearGapAfterLastLine());
    m_inlineContent->shrinkToFit();

    state().inlineContentCache.inlineItems().shrinkToFit();
    state().blockFormattingState.shrinkToFit();

    // FIXME: These needs to be incorporated into the partial damage.
    auto offsetAndGaps = m_inlineContent->firstLinePaginationOffset() + m_inlineContent->clearBeforeAfterGaps();
    damagedRect.expand({ 0, offsetAndGaps });
    return damagedRect;
}

void LineLayout::updateRenderTreePositions(const Vector<LineAdjustment>& lineAdjustments, const Layout::InlineLayoutState& inlineLayoutState, bool didDiscardContent)
{
    if (!m_inlineContent && !didDiscardContent)
        return;

    auto placedFloatsWritingMode = state().blockFormattingState.placedFloats().blockFormattingContextRoot().style().writingMode();

    auto visualAdjustmentOffset = [&](auto lineIndex) {
        if (lineAdjustments.isEmpty())
            return LayoutSize { };
        if (!placedFloatsWritingMode.isHorizontal())
            return LayoutSize { lineAdjustments[lineIndex].offset, 0_lu };
        return LayoutSize { 0_lu, lineAdjustments[lineIndex].offset };
    };

    if (m_inlineContent) {
        for (auto& box : m_inlineContent->displayContent().boxes) {
            if (box.isInlineBox() || box.isTextOrSoftLineBreak())
                continue;

            auto& layoutBox = box.layoutBox();
            if (!layoutBox.isAtomicInlineBox())
                continue;

            auto& renderer = downcast<RenderBox>(*box.layoutBox().rendererForIntegration());

            if (auto* layer = renderer.layer())
                layer->setIsHiddenByOverflowTruncation(box.isFullyTruncated());

            renderer.setLocation(Layout::toLayoutPoint(box.visualRectIgnoringBlockDirection().location()));
        }
    }

    HashMap<CheckedRef<const Layout::Box>, LayoutSize> floatPaginationOffsetMap;
    if (!lineAdjustments.isEmpty()) {
        for (auto& floatItem : state().blockFormattingState.placedFloats().list()) {
            if (!floatItem.layoutBox() || !floatItem.placedByLine())
                continue;
            auto adjustmentOffset = visualAdjustmentOffset(*floatItem.placedByLine());
            floatPaginationOffsetMap.add(*floatItem.layoutBox(), adjustmentOffset);
        }
    }

    for (CheckedRef layoutBox : formattingContextBoxes(rootLayoutBox())) {
        if (didDiscardContent)
            layoutBox->rendererForIntegration()->clearNeedsLayout();

        if (!layoutBox->isFloatingPositioned() && !layoutBox->isOutOfFlowPositioned())
            continue;
        if (layoutBox->isLineBreakBox())
            continue;
        CheckedRef renderer = downcast<RenderBox>(*layoutBox->rendererForIntegration());
        auto& logicalGeometry = layoutState().geometryForBox(layoutBox);

        if (layoutBox->isFloatingPositioned()) {
            // FIXME: Find out what to do with discarded (see line-clamp) floats in render tree.
            auto isInitialLetter = layoutBox->style().pseudoElementType() == PseudoElementType::FirstLetter;
            auto& floatingObject = flow().insertFloatingBox(renderer);
            auto [marginBoxVisualRect, borderBoxVisualRect] = Layout::IntegrationUtils::toMarginAndBorderBoxVisualRect(logicalGeometry, state().inlineContentConstraints->formattingRootBorderBoxSize(), placedFloatsWritingMode);

            auto paginationOffset = floatPaginationOffsetMap.getOptional(layoutBox);
            if (paginationOffset) {
                marginBoxVisualRect.move(*paginationOffset);
                borderBoxVisualRect.move(*paginationOffset);
            }
            if (isInitialLetter) {
                auto firstLineTrim = LayoutUnit { inlineLayoutState.firstLineStartTrimForInitialLetter() };
                marginBoxVisualRect.move(0_lu, -firstLineTrim);
                borderBoxVisualRect.move(0_lu, -firstLineTrim);
            }

            flow().placeFloatingBox(floatingObject, marginBoxVisualRect, { borderBoxVisualRect.x() - marginBoxVisualRect.x(), borderBoxVisualRect.y() - marginBoxVisualRect.y() });

            auto oldRect = renderer->borderBoxRectInContainer();
            renderer->setLocation(borderBoxVisualRect.location());

            if (renderer->checkForRepaintDuringLayout()) {
                auto hasMoved = oldRect.location() != renderer->location();
                if (hasMoved)
                    renderer->repaintDuringLayoutIfMoved(oldRect);
                else
                    renderer->repaint();
            }

            if (paginationOffset) {
                // Float content may be affected by the new position.
                renderer->markForPaginationRelayoutIfNeeded();
                renderer->layoutIfNeeded();
            }

            continue;
        }

        if (layoutBox->isOutOfFlowPositioned()) {
            ASSERT(renderer->layer());
            CheckedRef layer = *renderer->layer();
            auto borderBoxLogicalTopLeft = Layout::BoxGeometry::borderBoxTopLeft(logicalGeometry);
            auto previousStaticPosition = LayoutPoint { layer->staticInlinePosition(), layer->staticBlockPosition() };
            auto delta = borderBoxLogicalTopLeft - previousStaticPosition;
            auto hasStaticInlinePositioning = layoutBox->style().hasStaticInlinePosition(renderer->isHorizontalWritingMode());

            if (layoutBox->style().originalDisplay().isInlineType() && hasStaticInlinePositioning)
                renderer->move(delta.width(), delta.height());

            if (hasStaticInlinePositioning && layer->staticInlinePositionDirection() != logicalGeometry.staticPositionDirection())
                renderer->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
            layer->setStaticBlockPosition(borderBoxLogicalTopLeft.y());
            layer->setStaticInlinePosition(borderBoxLogicalTopLeft.x(), logicalGeometry.staticPositionDirection());
            continue;
        }
    }
}

FloatRect LineLayout::applySVGTextFragments(SVGTextFragmentMap&& fragmentMap)
{
    auto& boxes = m_inlineContent->displayContent().boxes;
    auto& lines = m_inlineContent->displayContent().lines;
    auto& fragments = m_inlineContent->svgTextFragmentsForBoxes();
    fragments.resize(m_inlineContent->displayContent().boxes.size());

    FloatRect fullBoundaries;

    struct Parent {
        size_t index;
        FloatRect boundaries;
    };
    Vector<Parent, 8> parentStack;

    auto popParent = [&](const Layout::Box* parent) {
        while (!parentStack.isEmpty() && &boxes[parentStack.last().index].layoutBox() != parent) {
            auto boundaries = parentStack.last().boundaries;
            boxes[parentStack.last().index].setRect(boundaries, boundaries);
            parentStack.removeLast();
            if (!parentStack.isEmpty())
                parentStack.last().boundaries.unite(boundaries);
            else
                fullBoundaries = boundaries;
        }
    };

    for (size_t i = 0; i < boxes.size(); ++i) {
        popParent(&boxes[i].layoutBox().parent());

        auto textBox = InlineIterator::svgTextBoxFor(*m_inlineContent, i);
        if (!textBox) {
            parentStack.append({ i, { } });
            continue;
        }

        auto it = fragmentMap.find(makeKey(*textBox));
        if (it != fragmentMap.end())
            fragments[i] = WTF::move(it->value);

        auto boundaries = textBox->calculateBoundariesIncludingSVGTransform();
        boxes[i].setRect(boundaries, boundaries);
        parentStack.last().boundaries.unite(boundaries);
    }

    popParent(nullptr);

    // Move so the top-left text box is at (0, 0).
    for (auto& box : boxes) {
        box.moveHorizontally(-fullBoundaries.x());
        box.moveVertically(-fullBoundaries.y());
    }

    if (lines.size())
        lines[0].setLineBoxRectForSVGText(FloatRect { { }, fullBoundaries.size() });

    return fullBoundaries;
}

void LineLayout::preparePlacedFloats()
{
    auto& placedFloats = state().blockFormattingState.placedFloats();
    placedFloats.clear();

    if (!flow().containsFloats())
        return;

    auto placedFloatsWritingMode = placedFloats.blockFormattingContextRoot().style().writingMode();
    auto placedFloatsIsLeftToRight = placedFloatsWritingMode.isLogicalLeftInlineStart();
    auto isHorizontalWritingMode = placedFloatsWritingMode.isHorizontal();
    for (auto& floatingObject : *flow().floatingObjectSet()) {
        if (!floatingObject->renderer())
            continue;

        auto& visualRect = floatingObject->frameRect();

        auto usedPosition = StyleComputedValueAdapter::usedFloat(*floatingObject->renderer());
        auto logicalPosition = (usedPosition == UsedFloat::Left) == placedFloatsIsLeftToRight ? Layout::PlacedFloats::Item::Position::Start : Layout::PlacedFloats::Item::Position::End;

        auto boxGeometry = Layout::BoxGeometry { };
        auto logicalRect = [&] {
            // FIXME: We are flooring here for legacy compatibility. See FloatingObjects::intervalForFloatingObject and RenderBlockFlow::clearFloats.
            auto logicalTop = isHorizontalWritingMode ? LayoutUnit(visualRect.y().floor()) : visualRect.x();
            auto logicalLeft = isHorizontalWritingMode ? visualRect.x() : LayoutUnit(visualRect.y().floor());
            auto logicalHeight = (isHorizontalWritingMode ? LayoutUnit(visualRect.maxY().floor()) : visualRect.maxX()) - logicalTop;
            auto logicalWidth = (isHorizontalWritingMode ? visualRect.maxX() : LayoutUnit(visualRect.maxY().floor())) - logicalLeft;
            if (!placedFloatsIsLeftToRight) {
                auto rootBorderBoxWidth = state().inlineContentConstraints->visualLeft() + state().inlineContentConstraints->horizontal().logicalWidth + state().inlineContentConstraints->horizontal().logicalLeft;
                logicalLeft = rootBorderBoxWidth - (logicalLeft + logicalWidth);
            }
            return LayoutRect { logicalLeft, logicalTop, logicalWidth, logicalHeight };
        }();

        boxGeometry.setTopLeft(logicalRect.location());
        boxGeometry.setContentBoxWidth(logicalRect.width());
        boxGeometry.setContentBoxHeight(logicalRect.height());
        boxGeometry.setBorder({ });
        boxGeometry.setPadding({ });
        boxGeometry.setHorizontalMargin({ });
        boxGeometry.setVerticalMargin({ });

        auto shapeOutsideInfo = floatingObject->renderer()->shapeOutsideInfo();
        RefPtr shape = shapeOutsideInfo ? &shapeOutsideInfo->computedShape() : nullptr;

        placedFloats.add({ logicalPosition, boxGeometry, logicalRect.location(), WTF::move(shape) });
    }
}

Vector<LineAdjustment> LineLayout::adjustContentForPagination(const Layout::BlockLayoutState& blockLayoutState, bool isPartialLayout)
{
    ASSERT(!state().lineDamage);

    if (!m_inlineContent)
        return { };

    auto& layoutState = *flow().view().frameView().layoutContext().layoutState();
    if (!layoutState.isPaginated())
        return { };

    bool allowLayoutRestart = !isPartialLayout;
    auto [adjustments, layoutRestartLine] = computeAdjustmentsForPagination(*m_inlineContent, state().blockFormattingState.placedFloats(), allowLayoutRestart, blockLayoutState, flow());

    if (!adjustments.isEmpty()) {
        adjustLinePositionsForPagination(*m_inlineContent, adjustments);
        m_inlineContent->setFirstLinePaginationOffset(adjustments[0].offset);
    }

    if (layoutRestartLine) {
        auto invalidation = Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() };
        auto canRestart = invalidation.restartForPagination(layoutRestartLine->index, layoutRestartLine->offset);
        if (!canRestart)
            state().lineDamage = { };
    }

    return adjustments;
}

void LineLayout::collectOverflow()
{
    if (!m_inlineContent)
        return;

    flow().addLayoutOverflow(LayoutRect { m_inlineContent->scrollableOverflow() });
    if (!flow().hasNonVisibleOverflow())
        flow().addVisualOverflow(LayoutRect { m_inlineContent->inkOverflow() });
}

InlineContent& LineLayout::ensureInlineContent()
{
    if (!m_inlineContent)
        m_inlineContent = makeUnique<InlineContent>(flow());
    return *m_inlineContent;
}

LayoutRect LineLayout::enclosingBorderBoxRectForImplementation(const RenderInline& renderInline) const
{
    if (!m_inlineContent)
        return { };

    // FIXME: This preserves existing output.
    if (!m_inlineContent->hasContentfulInFlowBox())
        return { };

    auto borderBoxLogicalRect = LayoutRect { Layout::BoxGeometry::borderBoxRect(layoutState().geometryForBox(*renderInline.layoutBox())) };
    return flow().writingMode().isHorizontal() ? borderBoxLogicalRect : borderBoxLogicalRect.transposedRect();
}

void LineLayout::shiftLinesByInBlockDirection(LayoutUnit blockShift)
{
    if (!m_inlineContent)
        return;
    bool isHorizontalWritingMode = flow().writingMode().isHorizontal();

    auto& displayContent = m_inlineContent->displayContent();
    for (size_t lineIndex = 0; lineIndex < displayContent.lines.size(); ++lineIndex)
        displayContent.moveLineInBlockDirection(lineIndex, blockShift);

    auto deltaX = isHorizontalWritingMode ? 0_lu : blockShift;
    auto deltaY = isHorizontalWritingMode ? blockShift : 0_lu;
    for (auto& box : m_inlineContent->displayContent().boxes) {
        if (isHorizontalWritingMode)
            box.moveVertically(blockShift);
        else
            box.moveHorizontally(blockShift);

        if (box.isAtomicInlineBox() || box.isBlockLevelBox()) {
            auto& renderer = downcast<RenderBox>(*box.layoutBox().rendererForIntegration());
            renderer.move(deltaX, deltaY);
        }
    }

    for (CheckedRef layoutBox : formattingContextBoxes(rootLayoutBox())) {
        if (layoutBox->isOutOfFlowPositioned() && layoutBox->style().hasStaticBlockPosition(isHorizontalWritingMode)) {
            if (auto* layerRenderer = dynamicDowncast<RenderLayerModelObject>(layoutBox->rendererForIntegration())) {
                if (auto* layer = layerRenderer->layer())
                    layer->setStaticBlockPosition(layer->staticBlockPosition() + blockShift);
            }
            if (auto* renderBox = dynamicDowncast<RenderBox>(layoutBox->rendererForIntegration()))
                renderBox->move(deltaX, deltaY);
        }
    }
}

bool LineLayout::insertedIntoTree(const RenderElement& parent, RenderObject& child)
{
    if (flow().style().isSkippedRootOrSkippedContent())
        return false;

    if (!m_inlineContent) {
        // This should only be called on partial layout.
        ASSERT_NOT_REACHED();
        return false;
    }

    CheckedRef childLayoutBox = BoxTreeUpdater { flow() }.insert(parent, child, child.previousSibling());
    if (CheckedPtr childInlineTextBox = dynamicDowncast<Layout::InlineTextBox>(childLayoutBox.get())) {
        auto invalidation = Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() };
        return invalidation.textInserted(*childInlineTextBox);
    }

    if (childLayoutBox->isLineBreakBox() || childLayoutBox->isReplacedBox() || childLayoutBox->isInlineBox()) {
        auto invalidation = Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() };
        return invalidation.inlineLevelBoxInserted(childLayoutBox);
    }

    ASSERT_NOT_IMPLEMENTED_YET();
    return false;
}

bool LineLayout::removedFromTree(const RenderElement& parent, RenderObject& child)
{
    if (flow().style().isSkippedRootOrSkippedContent())
        return false;

    if (!child.everHadLayout()) {
        ensureLineDamage().addDetachedBox(BoxTreeUpdater { flow() }.remove(parent, child));
        return false;
    }

    if (!m_inlineContent) {
        // This should only be called on partial layout.
        ASSERT_NOT_REACHED();
        return false;
    }

    CheckedRef childLayoutBox = *child.layoutBox();
    CheckedPtr childInlineTextBox = dynamicDowncast<Layout::InlineTextBox>(childLayoutBox.get());
    auto invalidation = Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() };
    auto boxIsInvalidated = childInlineTextBox ? invalidation.textWillBeRemoved(*childInlineTextBox) : childLayoutBox->isLineBreakBox() ? invalidation.inlineLevelBoxWillBeRemoved(childLayoutBox) : false;
    if (boxIsInvalidated)
        state().lineDamage->addDetachedBox(BoxTreeUpdater { flow() }.remove(parent, child));
    return boxIsInvalidated;
}

bool LineLayout::updateTextContent(const RenderText& textRenderer, std::optional<size_t> offset, size_t oldLength)
{
    if (flow().style().isSkippedRootOrSkippedContent())
        return false;

    if (!m_inlineContent) {
        // This is supposed to be only called on partial layout, but
        // RenderText::setText may be (force) called after min/max size computation and before layout.
        // We may need to invalidate anyway to clean up inline item list.
        return false;
    }

    BoxTreeUpdater::updateContent(textRenderer);

    auto invalidation = Layout::InlineInvalidation { ensureLineDamage(), state().inlineContentCache.inlineItems().content(), m_inlineContent->displayContent() };
    CheckedRef inlineTextBox = *textRenderer.layoutBox();
    if (!offset) {
        // Text content is entirely replaced.
        return invalidation.textInserted(inlineTextBox, { 0 });
    }

    if (*offset == oldLength) {
        // This is essentially just an append.
        return invalidation.textInserted(inlineTextBox);
    }

    int delta = inlineTextBox->content().length() - oldLength;
    return delta >= 0 ? invalidation.textInserted(inlineTextBox, offset) : invalidation.textWillBeRemoved(inlineTextBox, offset);
}

void LineLayout::releaseCaches(RenderView& view)
{
    for (CheckedRef renderer : descendantsOfType<RenderBlockFlow>(view)) {
        if (CheckedPtr lineLayout = renderer->inlineLayout())
            lineLayout->releaseCachesAndResetDamage();
    }
}

void LineLayout::releaseCachesAndResetDamage()
{
    state().inlineContentCache.inlineItems().content().clear();
    if (m_inlineContent)
        m_inlineContent->releaseCaches();
    if (state().lineDamage)
        Layout::InlineInvalidation::resetInlineDamage(*state().lineDamage);
}

void LineLayout::clearInlineContent()
{
    if (!m_inlineContent)
        return;
    m_inlineContent = nullptr;
}

Layout::InlineDamage& LineLayout::ensureLineDamage()
{
    if (!state().lineDamage)
        state().lineDamage = makeUnique<Layout::InlineDamage>();
    return *state().lineDamage;
}

bool LineLayout::contentNeedsVisualReordering() const
{
    return state().inlineContentCache.inlineItems().requiresVisualReordering();
}

} // namespace LayoutIntegration

class IntegratedLineLayoutLayout final : public LineLayoutLayoutClient, public RefCounted<IntegratedLineLayoutLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handle is shared by the line layouts of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    bool contains(const LayoutIntegration::LineLayout& lineLayout, const RenderElement& renderer) final { return lineLayout.containsImplementation(renderer); }
    LayoutRect enclosingBorderBoxRectFor(const LayoutIntegration::LineLayout& lineLayout, const RenderInline& renderer) final { return lineLayout.enclosingBorderBoxRectForImplementation(renderer); }
    void updateStyle(const RenderObject& renderer) final { LayoutIntegration::LineLayout::updateStyleImplementation(renderer); }
    bool rootStyleWillChange(LayoutIntegration::LineLayout& lineLayout, const RenderBlockFlow& root, const Style::ComputedStyle& newStyle) final { return lineLayout.rootStyleWillChangeImplementation(root, newStyle); }
    bool styleWillChange(LayoutIntegration::LineLayout& lineLayout, const RenderElement& renderer, const Style::ComputedStyle& newStyle, Style::Difference diff) final { return lineLayout.styleWillChangeImplementation(renderer, newStyle, diff); }
};

void installLineLayoutLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<LineLayoutLayoutClient>(adoptRef(*new IntegratedLineLayoutLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
