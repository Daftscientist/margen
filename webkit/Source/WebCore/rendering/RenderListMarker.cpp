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
#include <WebCore/ControlStageState.h>
#include <WebCore/NativeControlStageClients.h>
#include "RenderListMarkerText.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderListMarker);

RenderListMarker::RenderListMarker(RenderListItem& listItem, Style::ComputedStyle&& style)
    : RenderBox(Type::ListMarker, listItem.document(), WTF::move(style))
    , m_listItem(listItem)
{
    setInline(true);
    setBlockLevelReplacedOrAtomicInline(true); // pretend to be replaced
    ASSERT(isRenderListMarker());
}

// Do not add any code in below destructor. Add it to willBeDestroyed() instead.
RenderListMarker::~RenderListMarker() = default;

void RenderListMarker::willBeDestroyed()
{
    if (m_image)
        StyleImageRenderer(*protect(m_image)).removeClient(*this);
    RenderBox::willBeDestroyed();
}

static Style::Difference NODELETE adjustedStyleDifference(Style::Difference diff, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle)
{
    if (diff >= Style::DifferenceResult::Layout)
        return diff;
    // FIXME: Preferably we do this at Style::ComputedStyle::changeRequiresLayout but checking against pseudo(::marker) is not sufficient.
    auto needsLayout =
           oldStyle.listStylePosition() != newStyle.listStylePosition()
        || oldStyle.listStyleType() != newStyle.listStyleType()
        || oldStyle.display().isInlineType() != newStyle.display().isInlineType();
    return needsLayout ? Style::DifferenceResult::Layout : diff;
}

void RenderListMarker::styleWillChange(Style::Difference diff, const Style::ComputedStyle& newStyle)
{
    RenderBox::styleWillChange(adjustedStyleDifference(diff, style(), newStyle), newStyle);
}

void RenderListMarker::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    if (oldStyle)
        diff = adjustedStyleDifference(diff, *oldStyle, style());
    RenderBox::styleDidChange(diff, oldStyle);

    if (RefPtr newImage = style().listStyleImage().tryStyleImage(); m_image != newImage) {
        if (m_image)
            StyleImageRenderer(*protect(m_image)).removeClient(*this);
        m_image = WTF::move(newImage);
        if (m_image)
            StyleImageRenderer(*protect(m_image)).addClient(*this);
    }
}

bool RenderListMarker::isImage() const
{
    // `content` supersedes list-style-image (css-lists-3 §3.3), so a marker with generated content
    // is never treated as an image marker (affects inline margins, baseline, and layout attributes).
    return m_image && !protect(m_image)->errorOccurred() && !hasContent();
}

bool RenderListMarker::hasContent() const
{
    return document().settings().cssMarkerContentEnabled() && style().content().isData();
}

RenderBlockFlow* RenderListMarker::contentContainer() const
{
    // When the marker has generated content, its sole child is the anonymous
    // inline-block box holding that content (created by RenderTreeBuilder::List).
    return dynamicDowncast<RenderBlockFlow>(firstChild());
}

LayoutRect RenderListMarker::localSelectionRect()
{
    return LayoutRect(LayoutPoint(), borderBoxSize());
}

static String reversed(StringView string)
{
    auto length = string.length();
    if (length <= 1)
        return string.toString();
    std::span<char16_t> characters;
    auto result = String::createUninitialized(length, characters);
    for (unsigned i = 0; i < length; ++i)
        characters[i] = string[length - i - 1];
    return result;
}

FontCascade disclosureMarkerFontCascade(const Style::ComputedStyle& style, Document& document)
{
    auto fontDescription = FontCascadeDescription { style.fontDescription() };
    fontDescription.setFamilies({ { "system-ui"_s, FontFamilyKind::Generic } });
    auto fontCascade = FontCascade(WTF::move(fontDescription));
    fontCascade.update(document.fontSelector());
    return fontCascade;
}

auto textRunForContent(ListMarkerTextContent textContent, const Style::ComputedStyle& style) -> TextRunWithUnderlyingString
{
    ASSERT(!textContent.isEmpty());

    // Since the bidi algorithm doesn't run on this text, we instead reorder the characters here.
    // We use u_charDirection to figure out if the marker text is RTL and assume the suffix matches the surrounding direction.
    String textForRun;
    if (textContent.textDirection == TextDirection::LTR) {
        if (style.writingMode().isBidiLTR())
            textForRun = textContent.textWithSuffix;
        else
            textForRun = makeString(reversed(textContent.suffix()), textContent.textWithoutSuffix());
    } else {
        if (!style.writingMode().isBidiLTR())
            textForRun = reversed(textContent.textWithSuffix);
        else
            textForRun = makeString(reversed(textContent.textWithoutSuffix()), textContent.suffix());
    }
    auto textRun = RenderBlock::constructTextRun(textForRun, style);
    return { WTF::move(textRun), WTF::move(textForRun) };
}

void RenderListMarker::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    nativeControlPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

void RenderListMarker::layout()
{
    nativeControlLayoutClient(*this).layout(*this);
}

void RenderListMarker::imageChanged(WrappedImagePtr o, const IntRect* rect)
{
    if (parent()) {
        RefPtr image = m_image;
        if (image && o == image->data()) {
            if (borderBoxWidth() != StyleImageRenderer(*image).imageSize(this, style().usedZoom()).width() || borderBoxHeight() != StyleImageRenderer(*image).imageSize(this, style().usedZoom()).height() || image->errorOccurred())
                setNeedsLayoutAndInvalidateContentLogicalWidths();
            else
                repaint();
        }
    }
    RenderBox::imageChanged(o, rect);
}

void RenderListMarker::computeIntrinsicLogicalWidthContributions()
{
    nativeControlLayoutClient(*this).computeIntrinsicLogicalWidthContributions(*this);
}

bool RenderListMarker::isInside() const
{
    return style().listStylePosition() == ListStylePosition::Inside;
}

bool RenderListMarker::isDisclosureMarker() const
{
    auto counter = counterStyle();
    if (!counter)
        return false;
    auto system = counter->system();
    return system == CSSCounterStyleDescriptors::System::DisclosureClosed
        || system == CSSCounterStyleDescriptors::System::DisclosureOpen;
}

const RenderListItem* RenderListMarker::listItem() const
{
    return m_listItem.get();
}

Node* RenderListMarker::nodeForHitTest() const
{
    return m_listItem ? m_listItem->element() : nullptr;
}

LayoutRect RenderListMarker::selectionRectForRepaint(const RenderLayerModelObject*, bool)
{
    ASSERT(!needsLayout());
    return { };
}

RefPtr<CSSRegisteredCounterStyle> RenderListMarker::counterStyle() const
{
    auto counterStyle = style().listStyleType().tryCounterStyle();
    if (!counterStyle)
        return nullptr;
    return document().counterStyleRegistry().resolvedCounterStyle(*counterStyle);
}

bool RenderListMarker::widthUsesMetricsOfPrimaryFont() const
{
    // `content` supersedes list-style-type, so a content marker never draws a bullet glyph.
    if (hasContent())
        return false;
    auto& listType = style().listStyleType();
    return listType.isCircle() || listType.isDisc() || listType.isSquare();
}

} // namespace WebCore
