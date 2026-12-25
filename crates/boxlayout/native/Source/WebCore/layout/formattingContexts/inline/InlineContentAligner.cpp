/*
 * Copyright (C) 2023 Apple Inc. All rights reserved.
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

#include "config.h"
#include "InlineContentAligner.h"

#include "InlineFormattingContext.h"
#include "LayoutBoxInlines.h"
#include "LineLayoutResult.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "TextUtil.h"
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {
namespace Layout {

static inline void shiftDisplayBox(InlineDisplay::Box& displayBox, InlineLayoutUnit offset, InlineFormattingContext& inlineFormattingContext)
{
    if (!offset)
        return;
    auto writingMode = inlineFormattingContext.root().style().writingMode();
    if (writingMode.isLineOverLeft())
        displayBox.moveVertically(-offset);
    else
        writingMode.isHorizontal() ? displayBox.moveHorizontally(offset) : displayBox.moveVertically(offset);
    if (!displayBox.isTextOrSoftLineBreak() && !displayBox.isRootInlineBox())
        inlineFormattingContext.geometryForBox(displayBox.layoutBox()).moveHorizontally(LayoutUnit { offset });
}

static inline RubyBasePlacement rubyBasePlacement(auto& layoutBox, auto& placementList)
{
    auto placementEntry = placementList.find(layoutBox.ptr());
    return placementEntry != placementList.end() ? placementEntry->value : RubyBasePlacement { };
}

struct InlineBoxIndexAndExpansion {
    size_t index { 0 };
    InlineLayoutUnit expansion { 0.f };
};
static InlineBoxIndexAndExpansion expandInlineBoxToEncloseContent(size_t inlineBoxIndex, std::span<InlineDisplay::Box> displayBoxes, const HashMap<const Box*, RubyBasePlacement>& placementList, InlineFormattingContext& inlineFormattingContext)
{
    if (inlineBoxIndex >= displayBoxes.size() || !displayBoxes[inlineBoxIndex].isInlineBox()) {
        ASSERT_NOT_REACHED();
        return { inlineBoxIndex, { } };
    }

    auto& inlineBoxDisplayBox = displayBoxes[inlineBoxIndex];
    CheckedRef inlineBox = inlineBoxDisplayBox.layoutBox();
    auto descendantExpansion = InlineLayoutUnit { 0.f };
    size_t index = inlineBoxIndex + 1;
    while (index < displayBoxes.size() && &displayBoxes[index].layoutBox().parent() == inlineBox.ptr()) {
        if (displayBoxes[index].isInlineBox()) {
            auto indexAndExpansion = expandInlineBoxToEncloseContent(index, displayBoxes, placementList, inlineFormattingContext);
            index = indexAndExpansion.index;
            descendantExpansion += indexAndExpansion.expansion;
            continue;
        }
        ++index;
    }
    auto totalExpansion = rubyBasePlacement(inlineBox, placementList).trailingSpace + descendantExpansion;
    // Root inline box always has the correct size.
    if (!inlineBoxIndex || !totalExpansion)
        return { index, totalExpansion };

    // This could either be an ruby inline box (<ruby> or base) or an inline box enclosing <ruby> e.g. <span><ruby>.
    auto expand = [&] {
        auto writingMode = inlineFormattingContext.root().writingMode();
        writingMode.isHorizontal() ? inlineBoxDisplayBox.expandHorizontally(totalExpansion) : inlineBoxDisplayBox.expandVertically(totalExpansion);
        auto& boxGeometry = inlineFormattingContext.geometryForBox(inlineBoxDisplayBox.layoutBox());
        if (writingMode.isLineOverLeft()) {
            inlineBoxDisplayBox.setTop(inlineBoxDisplayBox.top() - totalExpansion);
            boxGeometry.setLeft(BoxGeometry::borderBoxLeft(boxGeometry) - LayoutUnit { totalExpansion });
        }
        boxGeometry.setContentBoxWidth(boxGeometry.contentBoxWidth() + LayoutUnit { totalExpansion });
    };
    expand();
    return { index, totalExpansion };
}

struct BaseIndexAndOffset {
    size_t index { 0 };
    InlineLayoutUnit offset { 0.f };
};
static BaseIndexAndOffset shiftRubyBaseContentByAlignmentOffset(BaseIndexAndOffset baseIndexAndContentOffset, std::span<InlineDisplay::Box> displayBoxes, const HashMap<const Box*, RubyBasePlacement>& placementList, InlineFormattingContext& inlineFormattingContext)
{
    auto baseIndex = baseIndexAndContentOffset.index;
    if (baseIndex >= displayBoxes.size() || !displayBoxes[baseIndex].isRubyBase()) {
        ASSERT_NOT_REACHED();
        return { baseIndexAndContentOffset.index, { } };
    }

    // Shift base content within the base (no resize) as part of the alignment process.
    CheckedRef rootBox = inlineFormattingContext.root();
    CheckedRef rubyBaseBox = displayBoxes[baseIndex].layoutBox();
    auto baseOffset = baseIndexAndContentOffset.offset;
    auto placement = rubyBasePlacement(rubyBaseBox, placementList);
    auto baseContentOffset = placement.contentOffset;
    size_t baseContentIndex = baseIndex + 1;

    while (baseContentIndex < displayBoxes.size()) {
        auto& displayBox = displayBoxes[baseContentIndex];
        CheckedRef layoutBox = displayBox.layoutBox();
        auto isInsideCurrentRubyBase = [&] {
            // Ruby content tends to produce flat structures.
            for (auto* ancestor = &layoutBox->parent(); ancestor; ancestor = &ancestor->parent()) {
                if (ancestor == rubyBaseBox.ptr())
                    return true;
                if (ancestor->isRubyBase() || ancestor->isRuby() || ancestor == rootBox.ptr())
                    return false;
            }
            return false;
        };
        if (!isInsideCurrentRubyBase())
            break;
        if (!layoutBox->isRubyAnnotationBox())
            shiftDisplayBox(displayBox, baseOffset + baseContentOffset, inlineFormattingContext);
        if (layoutBox->isRubyBase()) {
            auto baseContentEndIndexAndOffset = shiftRubyBaseContentByAlignmentOffset({ baseContentIndex, baseOffset + baseContentOffset }, displayBoxes, placementList, inlineFormattingContext);
            baseContentIndex = baseContentEndIndexAndOffset.index;
            baseOffset += baseContentEndIndexAndOffset.offset;
            continue;
        }
        ++baseContentIndex;
    }
    auto accumulatedOffset = placement.trailingSpace;
    accumulatedOffset += baseOffset;
    return { baseContentIndex, accumulatedOffset };
}

enum class IgnoreRubyRange : bool { No, Yes };
static void computedExpansions(std::span<Line::Run> runs, size_t hangingTrailingWhitespaceLength, ExpansionInfo& expansionInfo, IgnoreRubyRange ignoreRuby)
{
    // Collect and distribute the expansion opportunities.
    expansionInfo.opportunityCount = 0;
    expansionInfo.opportunityList.resizeToFit(runs.size());
    expansionInfo.behaviorList.resizeToFit(runs.size());
    auto lastExpansionIndexWithContent = std::optional<size_t> { };

    // Line start behaves as if we had an expansion here (i.e. first runs should not start with allowing left expansion).
    auto runIsAfterExpansion = true;
    // Trailing hanging whitespace sequence is ignored when computing the expansion opportunities. It is in runs of its own, see Line::detachHangingTrailingWhitespaceIfApplicable.
    auto hangingContentStartIndex = runs.size();
    for (auto index = runs.size(); index-- && hangingTrailingWhitespaceLength;) {
        if (!runs[index].isText())
            continue;
        if (runs[index].textContent().length > hangingTrailingWhitespaceLength) {
            ASSERT_NOT_REACHED();
            break;
        }
        hangingTrailingWhitespaceLength -= runs[index].textContent().length;
        hangingContentStartIndex = index;
    }
    for (size_t index = 0; index < runs.size(); ++index) {
        auto skipRubyContentIfApplicable = [&] {
            auto& rubyBox = runs[index].layoutBox();
            if (ignoreRuby == IgnoreRubyRange::No || !rubyBox.isRuby())
                return;
            runIsAfterExpansion = false;
            for (; index < runs.size(); ++index) {
                expansionInfo.behaviorList[index] = ExpansionBehavior::defaultBehavior();
                expansionInfo.opportunityList[index] = 0;
                auto& run = runs[index];
                if (run.isInlineBoxEnd() && &run.layoutBox() == &rubyBox) {
                    ++index;
                    return;
                }
            }
        };
        skipRubyContentIfApplicable();
        if (index >= runs.size())
            break;
        auto& run = runs[index];

        auto expansionBehavior = ExpansionBehavior::defaultBehavior();
        size_t expansionOpportunitiesInRun = 0;

        auto isHangingContent = index >= hangingContentStartIndex;
        if (run.isText() && !isHangingContent) {
            if (run.hasTextCombine() || run.layoutBox().style().textJustify() == TextJustify::None)
                expansionBehavior = ExpansionBehavior::forbidAll();
            else {
                expansionBehavior.left = runIsAfterExpansion ? ExpansionBehavior::Behavior::Forbid : ExpansionBehavior::Behavior::Allow;
                expansionBehavior.right = ExpansionBehavior::Behavior::Allow;
                auto& textContent = run.textContent();
                std::tie(expansionOpportunitiesInRun, runIsAfterExpansion) = FontCascade::expansionOpportunityCount(StringView(downcast<InlineTextBox>(run.layoutBox()).content()).substring(textContent.start, textContent.length), run.inlineDirection(), expansionBehavior);
            }
        } else if (run.isAtomicInlineBox())
            runIsAfterExpansion = false;

        expansionInfo.behaviorList[index] = expansionBehavior;
        expansionInfo.opportunityList[index] = expansionOpportunitiesInRun;
        expansionInfo.opportunityCount += expansionOpportunitiesInRun;

        if ((run.isText() && !isHangingContent) || run.isAtomicInlineBox())
            lastExpansionIndexWithContent = index;
    }
    // Forbid right expansion in the last run to prevent trailing expansion at the end of the line.
    if (lastExpansionIndexWithContent && expansionInfo.opportunityList[*lastExpansionIndexWithContent]) {
        expansionInfo.behaviorList[*lastExpansionIndexWithContent].right = ExpansionBehavior::Behavior::Forbid;
        if (runIsAfterExpansion) {
            // When the last run has an after expansion (e.g. CJK ideograph) we need to remove this trailing expansion opportunity.
            // Note that this is not about trailing collapsible whitespace as at this point we trimmed them all.
            ASSERT(expansionInfo.opportunityCount && expansionInfo.opportunityList[*lastExpansionIndexWithContent]);
            --expansionInfo.opportunityCount;
            --expansionInfo.opportunityList[*lastExpansionIndexWithContent];
        }
    }
}

InlineLayoutUnit InlineContentAligner::applyExpansionOnRange(std::span<Line::Run> runs, const ExpansionInfo& expansion, InlineLayoutUnit spaceToDistribute)
{
    ASSERT(spaceToDistribute > 0);
    ASSERT(expansion.opportunityCount);
    // Distribute the extra space.
    auto expansionToDistribute = spaceToDistribute / expansion.opportunityCount;
    auto accumulatedExpansion = InlineLayoutUnit { };
    for (size_t index = 0; index < runs.size(); ++index) {
        auto& run = runs[index];
        // Move runs by the accumulated expansion first
        run.moveHorizontally(accumulatedExpansion);
        // and expand.
        auto computedExpansion = expansionToDistribute * expansion.opportunityList[index];
        run.setExpansion({ expansion.behaviorList[index], computedExpansion });
        run.shrinkHorizontally(-computedExpansion);
        accumulatedExpansion += computedExpansion;
    }
    // Content grows as runs expand.
    return accumulatedExpansion;
}

static std::optional<size_t> lastRunIndexWithTab(const Line::RunList& runs)
{
    for (auto index = runs.size(); index--;) {
        auto& run = runs[index];
        if (!run.isText())
            continue;
        auto& textContent = run.textContent();
        CheckedRef inlineTextBox = downcast<InlineTextBox>(run.layoutBox());
        if (TextUtil::shouldPreserveSpacesAndTabs(inlineTextBox) && StringView { inlineTextBox->content() }.substring(textContent.start, textContent.length).contains(tabCharacter))
            return index;
    }
    return { };
}

InlineLayoutUnit InlineContentAligner::applyTextAlignJustify(Line::RunList& runs, InlineLayoutUnit spaceToDistribute, size_t hangingTrailingWhitespaceLength)
{
    if (runs.isEmpty()) {
        ASSERT_NOT_REACHED();
        return { };
    }

    if (spaceToDistribute <= 0)
        return { };

    // "If an element's white space is not collapsible, then the UA is not required to adjust its text for the purpose of justification and may
    // instead treat the text as having no justification opportunities. If the UA chooses to adjust the text, then it must ensure that tab stops
    // continue to line up as required by the white space processing rules." Text up to the last tab stays where it is, what follows is justified.
    // https://drafts.csswg.org/css-text-3/#text-align-property
    size_t firstRunToJustify = 0;
    if (auto tabRunIndex = lastRunIndexWithTab(runs)) {
        firstRunToJustify = *tabRunIndex + 1;

        auto& run = runs[*tabRunIndex];
        CheckedRef inlineTextBox = downcast<InlineTextBox>(run.layoutBox());
        auto runStart = run.textContent().start;
        auto runEnd = runStart + run.textContent().length;
        auto endOfTab = StringView { inlineTextBox->content() }.left(runEnd).reverseFind(tabCharacter) + 1;
        if (endOfTab < runEnd) {
            auto widthWithTab = std::min(run.logicalWidth(), TextUtil::width(inlineTextBox, run.style().fontCascade(), runStart, endOfTab, run.logicalLeft(), TextUtil::UseTrailingWhitespaceMeasuringOptimization::No));
            auto runAfterTab = run;
            runAfterTab.m_textContent.start = endOfTab;
            runAfterTab.m_textContent.length = runEnd - endOfTab;
            runAfterTab.m_lastNonWhitespaceContentStart = { };
            runAfterTab.moveHorizontally(widthWithTab);
            runAfterTab.shrinkHorizontally(widthWithTab);

            run.m_textContent.length = endOfTab - runStart;
            run.m_textContent.needsHyphen = false;
            run.m_trailingWhitespace = { };
            run.m_logicalWidth = widthWithTab;
            runs.insert(firstRunToJustify, runAfterTab);
        }
    }
    auto runsToJustify = runs.mutableSpan().subspan(firstRunToJustify);

    auto expansion = ExpansionInfo { };
    computedExpansions(runsToJustify, hangingTrailingWhitespaceLength, expansion, IgnoreRubyRange::Yes);
    // Anything to distribute?
    if (!expansion.opportunityCount)
        return { };
    return applyExpansionOnRange(runsToJustify, expansion, spaceToDistribute);
}

InlineLayoutUnit InlineContentAligner::applyRubyAlign(RubyAlign rubyAlign, std::span<Line::Run> runs, InlineLayoutUnit spaceToDistribute)
{
    if (runs.empty()) {
        ASSERT_NOT_REACHED();
        return { };
    }

    if (spaceToDistribute <= 0)
        return { };

    auto rangeHasInlineContent = [&] {
        for (auto& run : runs) {
            if (!run.isInlineBox() && !run.isOutOfFlow())
                return true;
        }
        return false;
    };
    if (!rangeHasInlineContent())
        return { };

    switch (rubyAlign) {
    case RubyAlign::Start:
        return { };
    case RubyAlign::Center:
        return spaceToDistribute / 2;
    case RubyAlign::SpaceBetween: {
        // The ruby content expands as defined for normal text justification (as defined by text-justify), except that if there are no
        // justification opportunities the content is centered.
        auto expansion = ExpansionInfo { };
        computedExpansions(runs, { }, expansion, IgnoreRubyRange::No);
        // Anything to distribute?
        if (!expansion.opportunityCount)
            return spaceToDistribute / 2;
        applyExpansionOnRange(runs, expansion, spaceToDistribute);
        return { };
    }
    case RubyAlign::SpaceAround: {
        auto expansion = ExpansionInfo { };
        computedExpansions(runs, { }, expansion, IgnoreRubyRange::No);
        // Anything to distribute?
        if (!expansion.opportunityCount)
            return spaceToDistribute / 2;
        // As for space-between except that there exists an extra justification opportunities whose space is distributed half before and half after the ruby content.
        auto extraExpansionOpportunitySpace = spaceToDistribute / (expansion.opportunityCount + 1);
        applyExpansionOnRange(runs, expansion, spaceToDistribute - extraExpansionOpportunitySpace);
        return extraExpansionOpportunitySpace / 2;
    }
    default:
        return { };
    }
}

void InlineContentAligner::placeRubyBaseContent(std::span<InlineDisplay::Box> displayBoxes, const HashMap<const Box*, RubyBasePlacement>& placementList, InlineFormattingContext& inlineFormattingContext)
{
    ASSERT(!placementList.isEmpty());

    auto baseIndexAndOffset = BaseIndexAndOffset { };
    while (baseIndexAndOffset.index < displayBoxes.size()) {
        auto& displayBox = displayBoxes[baseIndexAndOffset.index];
        shiftDisplayBox(displayBox, baseIndexAndOffset.offset, inlineFormattingContext);

        if (!displayBox.isRubyBase()) {
            ++baseIndexAndOffset.index;
            continue;
        }
        baseIndexAndOffset = shiftRubyBaseContentByAlignmentOffset(baseIndexAndOffset, displayBoxes, placementList, inlineFormattingContext);
    }

    expandInlineBoxToEncloseContent(0, displayBoxes, placementList, inlineFormattingContext);
}

void InlineContentAligner::adjustAnnotationContentWithAlignmentOffset(std::span<InlineDisplay::Box> displayBoxes, InlineLayoutUnit alignmentOffset, InlineFormattingContext& inlineFormattingContext)
{
    for (auto& displayBox : displayBoxes)
        shiftDisplayBox(displayBox, alignmentOffset, inlineFormattingContext);
}

}
}

