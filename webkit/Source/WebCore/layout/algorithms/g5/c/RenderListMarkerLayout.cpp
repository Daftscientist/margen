/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Andrew Wellington (proton@wiretapped.net)
 * Copyright (C) 2010 Daniel Bates (dbates@intudata.com)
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

// RenderListMarker's layout half (G5 C1): the marker's text or image and its inline margins, its intrinsic
// width, and layout itself (the size of the marker box, the size and baseline of generated content inside it
// and the offset of the marker from its list item's line). These are RenderListMarker member definitions
// moved here unchanged from rendering/RenderListMarker.cpp, which forwards layout() and
// computeIntrinsicLogicalWidthContributions() to them through IntegratedNativeControlLayout
// (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where each is RenderListMarker::<name>Implementation.
// The other members are called only from the layout half (RenderListItem's included) and keep their names.

#include "config.h"
#include "StyleImageRenderer.h"
#include "RenderListMarker.h"

#include "CSSCounterStyleDescriptors.h"
#include "CSSCounterStyleRegistry.h"
#include "CSSFontSelector.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "FontCascadeDescription.h"
#include "GraphicsContext.h"
#include "PaintInfoInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderLayer.h"
#include "RenderListItem.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleContent.h"
#include "StyleListStyleType.h"
#include "StyleScope.h"
#include "TextUtil.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <wtf/unicode/CharacterNames.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/RenderListMarkerText.h>

namespace WebCore {

RenderBox* RenderListMarker::parentBox(RenderBox& box)
{
    ASSERT(m_listItem);
    CheckedPtr multiColumnFlow = dynamicDowncast<RenderMultiColumnFlow>(m_listItem->enclosingFragmentedFlow());
    if (!multiColumnFlow)
        return box.parentBox();
    auto* placeholder = multiColumnFlow->findColumnSpannerPlaceholder(box);
    return placeholder ? placeholder->parentBox() : box.parentBox();
};

void RenderListMarker::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());

    LayoutUnit blockOffset;
    for (auto* ancestor = parentBox(*this); ancestor && ancestor != m_listItem.get(); ancestor = parentBox(*ancestor))
        blockOffset += ancestor->logicalTop();

    m_lineLogicalOffsetForListItem = m_listItem->logicalLeftOffsetForLine(blockOffset);
    m_lineOffsetForListItem = writingMode().isLogicalLeftInlineStart() ? m_lineLogicalOffsetForListItem : m_listItem->logicalRightOffsetForLine(blockOffset);

    if (CheckedPtr container = contentContainer()) {
        updateInlineMarginsAndContent();
        layoutContentContainer(*container);
    } else if (isImage()) {
        updateInlineMarginsAndContent();
        RefPtr image = m_image;
        setBorderBoxWidth(StyleImageRenderer(*image).imageSize(this, style().usedZoom()).width());
        setBorderBoxHeight(StyleImageRenderer(*image).imageSize(this, style().usedZoom()).height());
        m_layoutBounds = { borderBoxHeight(), 0 };
    } else {
        setLogicalWidth(minContentLogicalWidthContribution());
        setLogicalHeight(style().metricsOfPrimaryFont().intHeight());
        m_layoutBounds = layoutBoundForTextContent(textWithSuffix());
    }

    setMarginStart(0);
    setMarginEnd(0);

    if (auto fixedStartMargin = style().marginStart().tryFixed())
        setMarginStart(LayoutUnit(fixedStartMargin->resolveZoom(style().usedZoomForLength())));
    if (auto fixedEndMargin = style().marginEnd().tryFixed())
        setMarginEnd(LayoutUnit(fixedEndMargin->resolveZoom(style().usedZoomForLength())));

    clearNeedsLayout();
}

void RenderListMarker::layoutContentContainer(RenderBlockFlow& container)
{
    // The marker participates in its list item's line as a single atomic inline. Lay its
    // generated-content subtree out at its max-content (shrink-to-fit) width, like an
    // inline-block, then adopt the resulting size and baseline.
    auto contentLogicalWidth = container.maxContentLogicalWidthContribution();
    container.setOverridingBorderBoxLogicalWidth(contentLogicalWidth);
    container.setNeedsLayout(MarkingBehavior::MarkOnlyThis);
    container.layoutIfNeeded();
    container.clearOverridingBorderBoxLogicalWidth();

    setLogicalWidth(container.logicalWidth());
    setLogicalHeight(container.logicalHeight());

    // The inline formatting context aligns the marker box on the marker's primary-font baseline
    // (like a text marker; see InlineLineBoxBuilder), then we paint the content box at the marker
    // box origin. Offset the content box along the block axis so its own first-line baseline lands
    // on that font baseline — otherwise the content's line-box half-leading shifts it off the list
    // item's baseline. Logical setters keep this correct in vertical writing modes.
    auto markerAscent = LayoutUnit { style().metricsOfPrimaryFont().ascent() };
    auto contentBaseline = container.firstLineBaseline().value_or(container.logicalHeight());
    container.setLogicalTop(markerAscent - contentBaseline);

    m_layoutBounds = { contentBaseline, container.logicalHeight() - contentBaseline };

    // The content box can extend outside the marker's border box (its baseline offset may be
    // negative, or the content taller than the marker font), so record its overflow. The marker
    // overrides layout() and otherwise reports no overflow, which would clip/mis-repaint the content.
    clearOverflow();
    addLayoutOverflow({ container.location(), container.borderBoxSize() });
    auto contentVisualOverflow = container.visualOverflowRect();
    contentVisualOverflow.moveBy(container.location());
    addVisualOverflow(contentVisualOverflow);
}

void RenderListMarker::updateInlineMarginsAndContent()
{
    // FIXME: It's messy to use the preferredLogicalWidths dirty bit for this optimization, also unclear if this is premature optimization.
    if (hasInvalidContentLogicalWidths())
        updateContent();
    updateInlineMargins();
}

void RenderListMarker::updateContent()
{
    if (hasContent()) {
        // css-lists-3 §3.3: `content` (not normal) supersedes list-style-image/type. The generated
        // content lives in the anonymous inline-block contentContainer(); the marker has no text/image.
        m_textContent = { };
        return;
    }

    if (isImage()) {
        // FIXME: This is a somewhat arbitrary width.
        LayoutUnit bulletWidth = style().metricsOfPrimaryFont().intAscent() / 2_lu;
        LayoutSize defaultBulletSize(bulletWidth, bulletWidth);
        LayoutSize imageSize = calculateImageIntrinsicDimensions(m_image.get(), defaultBulletSize, ScaleByUsedZoom::No);
        StyleImageRenderer(*protect(m_image)).setContainerContextForRenderer(*this, imageSize, style().usedZoom());
        m_textContent = {
            .textWithSuffix = emptyString(),
            .textWithoutSuffixLength = 0,
            .textDirection = TextDirection::LTR,
        };
        return;
    }

    auto contentTextDirection = [&](auto content) {
        if (!content.length())
            return TextDirection::LTR;
        // FIXME: Depending on the string value, we may need the real bidi algorithm. (rdar://106139180)
        // Also we may need to start checking for the entire content for directionality (and whether we need to check for additional
        // directionality characters like U_RIGHT_TO_LEFT_EMBEDDING).
        auto bidiCategory = u_charDirection(content[0]);
        if (bidiCategory != U_RIGHT_TO_LEFT && bidiCategory != U_RIGHT_TO_LEFT_ARABIC)
            return TextDirection::LTR;
        return TextDirection::RTL;
    };

    WTF::switchOn(style().listStyleType(),
        [&](const CSS::Keyword::None&) {
            m_textContent = {
                .textWithSuffix = " "_s,
                .textWithoutSuffixLength = 0,
                .textDirection = TextDirection::LTR,
            };
        },
        [&](const Style::String& identifier) {
            m_textContent = {
                .textWithSuffix = identifier.value,
                .textWithoutSuffixLength = identifier.value.length(),
                .textDirection = contentTextDirection(StringView { identifier.value }),
            };
        },
        [&](const Style::CounterStyle&) {
            auto counter = counterStyle();
            ASSERT(counter);

            auto text = makeString(counter->prefix().text, counter->text(m_listItem->value(), writingMode()));
            m_textContent = {
                .textWithSuffix = makeString(text, counter->suffix().text),
                .textWithoutSuffixLength = text.length(),
                .textDirection = contentTextDirection(text),
            };
        }
    );
}

void RenderListMarker::computeIntrinsicLogicalWidthContributionsImplementation()
{
    ASSERT(hasInvalidContentLogicalWidths());
    updateContent();

    if (CheckedPtr container = contentContainer()) {
        // The marker is non-wrapping, so its min- and max-content widths are both the
        // content's max-content width.
        auto logicalWidth = container->maxContentLogicalWidthContribution();
        m_minContentLogicalWidthContribution = logicalWidth;
        m_maxContentLogicalWidthContribution = logicalWidth;
        clearContentLogicalWidthsInvalidation();
        updateInlineMargins();
        return;
    }

    if (isImage()) {
        LayoutSize imageSize = LayoutSize(StyleImageRenderer(*protect(m_image)).imageSize(this, style().usedZoom()));
        m_maxContentLogicalWidthContribution = writingMode().isHorizontal() ? imageSize.width() : imageSize.height();
        m_minContentLogicalWidthContribution = m_maxContentLogicalWidthContribution;
        clearContentLogicalWidthsInvalidation();
        updateInlineMargins();
        return;
    }

    std::optional<FontCascade> systemUIFontCascade;
    // Use system-ui font for disclosure triangles
    if (isDisclosureMarker())
        systemUIFontCascade = disclosureMarkerFontCascade(style(), protect(document()));

    auto& font = systemUIFontCascade ? *systemUIFontCascade : style().fontCascade();

    LayoutUnit logicalWidth;
    if (widthUsesMetricsOfPrimaryFont())
        logicalWidth = (font.metricsOfPrimaryFont().intAscent() * 2 / 3 + 1) / 2 + 2;
    else if (!m_textContent.isEmpty())
        logicalWidth = font.width(textRunForContent(m_textContent, style()));

    m_minContentLogicalWidthContribution = logicalWidth;
    m_maxContentLogicalWidthContribution = logicalWidth;

    clearContentLogicalWidthsInvalidation();

    updateInlineMargins();
}

void RenderListMarker::updateInlineMargins()
{
    constexpr int markerPadding = 7;
    const FontMetrics& fontMetrics = style().metricsOfPrimaryFont();

    auto marginsForInsideMarker = [&]() -> std::pair<LayoutUnit, LayoutUnit> {
        if (isImage())
            return { 0, markerPadding };

        if (widthUsesMetricsOfPrimaryFont())
            return { -1, fontMetrics.intAscent() - minContentLogicalWidthContribution() + 1 };

        return { };
    };

    auto marginsForOutsideMarker = [&]() -> std::pair<LayoutUnit, LayoutUnit> {
        if (isImage())
            return { -minContentLogicalWidthContribution() - markerPadding, markerPadding };

        int offset = fontMetrics.intAscent() * 2 / 3;
        if (widthUsesMetricsOfPrimaryFont())
            return { -offset - markerPadding - 1, offset + markerPadding + 1 - minContentLogicalWidthContribution() };

        if (m_textContent.isEmpty() && !contentContainer())
            return { };

        return { -minContentLogicalWidthContribution(), 0 };
    };

    auto [marginStart, marginEnd] = isInside() ? marginsForInsideMarker() : marginsForOutsideMarker();
    auto zoom = style().usedZoomForLength().value;

    mutableStyle().setMarginStart(Style::MarginEdge::Fixed { marginStart / zoom });
    mutableStyle().setMarginEnd(Style::MarginEdge::Fixed { marginEnd / zoom });
}

std::pair<float, float> RenderListMarker::layoutBoundForTextContent(String text) const
{
    // FIXME: This should be part of InlineBoxBuilder (webkit.org/b/294342)
    // This is essentially what we do in LineBoxBuilder::enclosingAscentDescentWithFallbackFonts.
    auto ascentAndDescent = [&] (auto& fontMetrics) {
        auto ascent = fontMetrics.ascent();
        auto descent = fontMetrics.descent();
        auto halfLeading = (fontMetrics.lineSpacing() - (ascent + descent)) / 2.f;
        return std::pair<float, float> { ascent + halfLeading, descent + halfLeading };
    };
    auto& style = this->style();
    auto& metricsOfPrimaryFont = style.metricsOfPrimaryFont();
    auto primaryFontHeight = metricsOfPrimaryFont.height();

    if (style.lineHeight().isNormal()) {
        auto maxAscentAndDescent = ascentAndDescent(metricsOfPrimaryFont);

        for (Ref fallbackFont : Layout::TextUtil::fallbackFontsForText(text, style, Layout::TextUtil::IncludeHyphen::No)) {
            auto& fontMetrics = fallbackFont->fontMetrics();
            if (primaryFontHeight >= fontMetrics.height()) {
                // FIXME: Figure out why certain symbols (e.g. disclosure-open) would initiate fallback fonts with just slightly different (subpixel) metrics.
                // This is mainly about preserving legacy behavior.
                continue;
            }
            auto ascentDescent = ascentAndDescent(fontMetrics);
            maxAscentAndDescent.first = std::max(maxAscentAndDescent.first, ascentDescent.first);
            maxAscentAndDescent.second = std::max(maxAscentAndDescent.second, ascentDescent.second);
        }
        return { maxAscentAndDescent.first, maxAscentAndDescent.second };
    }

    auto primaryFontAscentAndDescent = ascentAndDescent(metricsOfPrimaryFont);
    auto halfLeading = (style.computedLineHeight() - (primaryFontAscentAndDescent.first + primaryFontAscentAndDescent.second)) / 2.f;
    return { primaryFontAscentAndDescent.first + halfLeading, primaryFontAscentAndDescent.second + halfLeading };
}

} // namespace WebCore
