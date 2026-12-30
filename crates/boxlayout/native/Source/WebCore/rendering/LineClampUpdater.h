/**
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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

#pragma once

#include "RenderLayoutState.h"
#include <WebCore/LocalFrameViewBase.h>
#include <WebCore/RenderView.h>
#include <WebCore/StylePrimitiveNumericTypes.h>
#include <WebCore/StyleMaximumLines.h>
#include <wtf/CheckedPtr.h>

namespace WebCore {

// Whether the lines after the clamp are left out. collapse would also take the boxes after it out of the layout, and
// -webkit-legacy would only hide them; both are laid out like discard, which is what line-clamp used to set.
inline bool discardsLinesAfterClamp(OverflowContinue overflowContinue)
{
    switch (overflowContinue) {
    case OverflowContinue::Normal:
        return false;
    case OverflowContinue::Discard:
    case OverflowContinue::Collapse:
    case OverflowContinue::WebkitLegacy:
        return true;
    }
    ASSERT_NOT_REACHED();
    return false;
}

class LineClampUpdater {
public:
    // The number of lines is given for a box that clamps at its own height, where 'max-lines' does not have it.
    LineClampUpdater(const RenderBlock& blockContainer, std::optional<size_t> maximumLinesForHeight = { });
    ~LineClampUpdater();

private:
    CheckedPtr<const RenderBlock> m_blockContainer;
    std::optional<RenderLayoutState::LineClamp> m_previousLineClamp { };
    std::optional<RenderLayoutState::LegacyLineClamp> m_skippedLegacyLineClampToRestore { };
    // Whether the lines in this block container are lines of the clamped box around it.
    bool m_countsLinesForPreviousLineClamp { false };
    bool m_hasOwnLineClamp { false };
};

// In a multicol container 'continue: collapse' does what 'auto' does, so 'line-clamp' has no effect there.
// https://drafts.csswg.org/css-overflow-4/#continue
inline bool ignoresLineClampForColumns(const RenderBlock& blockContainer)
{
    if (blockContainer.style().overflowContinue() != OverflowContinue::Collapse)
        return false;
    CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(blockContainer);
    return blockFlow && blockFlow->multiColumnFlow();
}

// The number of lines after which the block container itself clamps.
inline std::optional<size_t> maximumLinesOfBlockContainer(const RenderBlock& blockContainer)
{
    // '-webkit-line-clamp' sets 'continue: -webkit-legacy', which has an effect on a '-webkit-box' only. RenderDeprecatedFlexibleBox looks after that.
    if (blockContainer.style().overflowContinue() == OverflowContinue::WebkitLegacy)
        return { };
    if (ignoresLineClampForColumns(blockContainer))
        return { };
    if (auto maximumLines = blockContainer.style().maxLines().tryValue())
        return static_cast<size_t>(maximumLines->value);
    return { };
}

// 'line-clamp: auto', which is 'continue: collapse' without 'max-lines': the clamp point is where the content would overflow the height of the box.
// https://drafts.csswg.org/css-overflow-4/#auto-clamp-point
inline bool clampsAtLogicalHeight(const RenderBlock& blockContainer)
{
    auto overflowContinue = blockContainer.style().overflowContinue();
    return (overflowContinue == OverflowContinue::Collapse || overflowContinue == OverflowContinue::Discard) && !blockContainer.style().maxLines().tryValue()
        && !ignoresLineClampForColumns(blockContainer);
}

inline LineClampUpdater::LineClampUpdater(const RenderBlock& blockContainer, std::optional<size_t> maximumLinesForHeight)
    : m_blockContainer(blockContainer)
{
    auto* layoutState = m_blockContainer->view().frameView().layoutContext().layoutState();
    if (!layoutState)
        return;

    m_previousLineClamp = layoutState->lineClamp();
    auto maximumLines = maximumLinesForHeight ? maximumLinesForHeight : maximumLinesOfBlockContainer(blockContainer);
    auto topLevelLineClamp = maximumLines ? std::make_optional(RenderLayoutState::LineClamp { *maximumLines, discardsLinesAfterClamp(blockContainer.style().overflowContinue()) }) : std::nullopt;

    if (blockContainer.isFieldset() || blockContainer.isNonReplacedAtomicInlineLevelBox()) {
        // Line clamp does not cross into the interior of an atomic inline-level box. The box can have a clamp of its own, but the rows of a
        // text control stay as they are.
        layoutState->setLineClamp(blockContainer.isFieldset() || blockContainer.isRenderTextControl() ? std::nullopt : topLevelLineClamp);

        m_skippedLegacyLineClampToRestore = layoutState->legacyLineClamp();
        layoutState->setLegacyLineClamp({ });
        return;
    }

    if (topLevelLineClamp) {
        m_hasOwnLineClamp = true;
        m_countsLinesForPreviousLineClamp = m_previousLineClamp && !blockContainer.establishesIndependentFormattingContext();
        layoutState->setLineClamp(topLevelLineClamp);
        return;
    }

    if (m_previousLineClamp) {
        // Propagated line clamp.
        if (blockContainer.establishesIndependentFormattingContext()) {
            // Contents of descendants that establish independent formatting contexts are skipped over while counting line boxes.
            layoutState->setLineClamp({ });
            return;
        }
        m_countsLinesForPreviousLineClamp = true;
        auto effectiveShouldDiscard = m_previousLineClamp->shouldDiscardOverflow  || discardsLinesAfterClamp(m_blockContainer->style().overflowContinue());
        layoutState->setLineClamp(RenderLayoutState::LineClamp { m_previousLineClamp->maximumLines, effectiveShouldDiscard });
        return;
    }
}

inline LineClampUpdater::~LineClampUpdater()
{
    auto* layoutState = m_blockContainer->view().frameView().layoutContext().layoutState();
    if (!layoutState)
        return;

    if (m_skippedLegacyLineClampToRestore)
        layoutState->setLegacyLineClamp(m_skippedLegacyLineClampToRestore);

    if (!m_previousLineClamp) {
        layoutState->setLineClamp({ });
        return;
    }

    if (!m_countsLinesForPreviousLineClamp) {
        layoutState->setLineClamp(m_previousLineClamp);
        return;
    }

    auto remainingLines = m_previousLineClamp->maximumLines;
    if (CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(m_blockContainer.get()); blockFlow && blockFlow->childrenInline())
        remainingLines -= std::min(remainingLines, static_cast<size_t>(blockFlow->lineCount()));
    else if (auto lineClamp = layoutState->lineClamp(); lineClamp && !m_hasOwnLineClamp) {
        // The block children took their lines off already.
        remainingLines = std::min(remainingLines, lineClamp->maximumLines);
    }
    layoutState->setLineClamp(RenderLayoutState::LineClamp { remainingLines, m_previousLineClamp->shouldDiscardOverflow });
}

}
