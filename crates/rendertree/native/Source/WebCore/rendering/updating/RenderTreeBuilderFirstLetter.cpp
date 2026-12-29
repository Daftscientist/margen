/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2007 David Smith (catfish.man@gmail.com)
 * Copyright (C) 2003-2024 Apple Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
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

#include "config.h"
#include "RenderTreeBuilderFirstLetter.h"

#include "FontCascade.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "PseudoElementRequest.h"
#include "RenderBlock.h"
#include "RenderButton.h"
#include "RenderCounter.h"
#include "RenderInline.h"
#include "RenderObjectDocument.h"
#include "RenderSVGText.h"
#include "RenderTable.h"
#include "RenderTextFragment.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleChange.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/WeakHashMap.h>
#include <wtf/text/CharacterProperties.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTreeBuilder::FirstLetter);

// The style of the first letter of `block`, whose text is in `firstLetterContainer`: the block itself or a box inside it.
static std::optional<Style::ComputedStyle> styleForFirstLetter(const RenderBlock& block, const RenderElement& firstLetterContainer)
{
    auto& styleContainer = firstLetterContainer.isAnonymous() ? *firstLetterContainer.firstNonAnonymousAncestor() : firstLetterContainer;
    auto* style = styleContainer.style().pseudoElementStyle({ PseudoElementType::FirstLetter });
    // The style composer resolves it for the boxes that can have the text by their place in the document. Which box has the text
    // is known here, and changes without a new style for the box: when the one before it leaves, for example.
    std::unique_ptr<Style::ComputedStyle> resolvedStyle;
    if (!style) {
        resolvedStyle = block.resolvePseudoElementStyle({ PseudoElementType::FirstLetter }, &styleContainer.style());
        style = resolvedStyle.get();
    }
    if (!style)
        return { };

    auto firstLetterStyle = Style::ComputedStyle::clone(*style);

    // If we have an initial letter drop that is >= 1, then we need to force floating to be on.
    if (firstLetterStyle.initialLetter().drop() >= 1 && firstLetterStyle.floating() == Float::None)
        firstLetterStyle.setFloating(firstLetterStyle.writingMode().isBidiLTR() ? Float::Left : Float::Right);

    // We have to compute the correct font-size for the first-letter if it has an initial letter height set.
    auto* paragraph = firstLetterContainer.isRenderBlockFlow() ? &firstLetterContainer : firstLetterContainer.containingBlock();
    if (firstLetterStyle.initialLetter().height() >= 1 && firstLetterStyle.metricsOfPrimaryFont().capHeight() && paragraph->style().metricsOfPrimaryFont().capHeight()) {
        // FIXME: For ideographic baselines, we want to go from line edge to line edge. This is equivalent to (N-1)*line-height + the font height.
        // We don't yet support ideographic baselines.
        // For an N-line first-letter and for alphabetic baselines, the cap-height of the first letter needs to equal (N-1)*line-height of paragraph lines + cap-height of the paragraph
        // Mathematically we can't rely on font-size, since font().height() doesn't necessarily match. For reliability, the best approach is simply to
        // compare the final measured cap-heights of the two fonts in order to get to the closest possible value.
        firstLetterStyle.setLineBoxContain({ Style::WebkitLineBoxContainValue::InitialLetter });
        int lineHeight = paragraph->style().computedLineHeight();

        // Set the font to be one line too big and then ratchet back to get to a precise fit. We can't just set the desired font size based off font height metrics
        // because many fonts bake ascent into the font metrics. Therefore we have to look at actual measured cap height values in order to know when we have a good fit.
        auto newFontDescription = firstLetterStyle.fontDescription();
        float capRatio = firstLetterStyle.metricsOfPrimaryFont().capHeight().value() / firstLetterStyle.computedFontSize();
        float startingFontSize = ((firstLetterStyle.initialLetter().height() - 1) * lineHeight + paragraph->style().metricsOfPrimaryFont().intCapHeight()) / capRatio;
        newFontDescription.setSpecifiedSize(startingFontSize);
        newFontDescription.setComputedSize(startingFontSize);
        firstLetterStyle.setFontDescription(WTF::move(newFontDescription));

        int desiredCapHeight = (firstLetterStyle.initialLetter().height() - 1) * lineHeight + paragraph->style().metricsOfPrimaryFont().intCapHeight();
        int actualCapHeight = firstLetterStyle.metricsOfPrimaryFont().intCapHeight();
        while (actualCapHeight > desiredCapHeight) {
            auto newFontDescription = firstLetterStyle.fontDescription();
            newFontDescription.setSpecifiedSize(newFontDescription.specifiedSize() - 1);
            newFontDescription.setComputedSize(newFontDescription.computedSize() -1);
            firstLetterStyle.setFontDescription(WTF::move(newFontDescription));
            actualCapHeight = firstLetterStyle.metricsOfPrimaryFont().intCapHeight();
        }
    }

    firstLetterStyle.setPseudoElementIdentifier({ { PseudoElementType::FirstLetter } });
    // Force inline display (except for floating first-letters).
    firstLetterStyle.setDisplay(firstLetterStyle.floating() != Float::None ? Style::DisplayType::BlockFlow : Style::DisplayType::InlineFlow);
    // CSS2 says first-letter can't be positioned.
    firstLetterStyle.setPosition(PositionType::Static);

    return firstLetterStyle;
}

// https://drafts.csswg.org/css-pseudo/#first-letter-pattern
static inline bool isPrecedingPunctuationForFirstLetter(char32_t c)
{
    return isPunctuation(c);
}

static inline bool isFollowingPunctuationForFirstLetter(char32_t c)
{
    auto mask = U_GET_GC_MASK(c);
    return (mask & U_GC_P_MASK) && !(mask & (U_GC_PS_MASK | U_GC_PD_MASK));
}

static inline bool isPrecedingTypographicSpaceForFirstLetter(char32_t c)
{
    if (c == ideographicSpace)
        return false;
    return U_GET_GC_MASK(c) & U_GC_ZS_MASK;
}

// https://drafts.csswg.org/css-text/#word-separator
static inline bool isWordSeparator(char32_t c)
{
    switch (c) {
    case ' ':
    case noBreakSpace:
    case ethiopicWordspace:
    case aegeanWordSeparatorLine:
    case aegeanWordSeparatorDot:
    case ugariticWordDivider:
    case phoenicianWordSeparator:
        return true;
    }
    return false;
}

static inline bool isFollowingTypographicSpaceForFirstLetter(char32_t c)
{
    if (isWordSeparator(c))
        return false;
    return isPrecedingTypographicSpaceForFirstLetter(c);
}

static inline bool shouldSkipBeforeFirstLetter(char32_t c)
{
    // isASCIIWhitespace covers HTML source whitespace that may still be present
    // in originalText() before whitespace collapsing.
    return isASCIIWhitespace(c)
        || isPrecedingPunctuationForFirstLetter(c)
        || isPrecedingTypographicSpaceForFirstLetter(c);
}

static bool isDutchIJDigraph(StringView text, unsigned offset)
{
    if (offset + 1 >= text.length())
        return false;
    auto first = text[offset];
    auto second = text[offset + 1];
    return (first == 'i' && second == 'j') || (first == 'I' && second == 'J');
}

static unsigned firstLetterLength(StringView text, const AtomString& specifiedLocale)
{
    if (text.isEmpty())
        return 0;

    unsigned length = 0;

    // Account for leading spaces and punctuation.
    while (length < text.length() && shouldSkipBeforeFirstLetter(text.codePointAt(length)))
        length += numCodeUnitsInGraphemeClusters(text.substring(length), 1);

    // Account for first grapheme cluster.
    length += numCodeUnitsInGraphemeClusters(text.substring(length), 1);

    // In Dutch, "ij" is a digraph treated as a single letter for ::first-letter.
    if (length < text.length() && isDutchLocale(specifiedLocale) && isDutchIJDigraph(text, length - 1))
        length += numCodeUnitsInGraphemeClusters(text.substring(length), 1);

    // Keep looking for following punctuation and intervening typographic space,
    // but avoid accumulating just whitespace into the :first-letter.
    unsigned numCodeUnits = 0;
    for (unsigned scanLength = length; scanLength < text.length(); scanLength += numCodeUnits) {
        char32_t c = text.codePointAt(scanLength);

        bool isFollowingPunctuation = isFollowingPunctuationForFirstLetter(c);
        if (!isFollowingPunctuation && !isFollowingTypographicSpaceForFirstLetter(c))
            break;

        numCodeUnits = numCodeUnitsInGraphemeClusters(text.substring(scanLength), 1);

        if (isFollowingPunctuation)
            length = scanLength + numCodeUnits;
    }

    return length;
}

// The text before it was split. Generated text has no node that knows it, but the box of the first letter has the other part.
static String fullTextOf(const RenderTextFragment& remainingText)
{
    if (RefPtr textNode = remainingText.textNode())
        return textNode->data();
    auto* firstLetter = remainingText.firstLetter();
    auto* letterText = firstLetter ? dynamicDowncast<RenderText>(firstLetter->firstChild()) : nullptr;
    return letterText ? makeString(letterText->originalText(), remainingText.originalText()) : remainingText.originalText();
}

static bool supportsFirstLetter(RenderBlock& block)
{
    if (is<RenderButton>(block))
        return true;
    if (!is<RenderBlockFlow>(block))
        return false;
    if (is<RenderSVGText>(block))
        return false;
    return block.canHaveGeneratedChildren();
}

RenderTreeBuilder::FirstLetter::FirstLetter(RenderTreeBuilder& builder)
    : m_builder(builder)
{
}

// The box of the first letter of each block that has one.
static SingleThreadWeakHashMap<RenderBlock, SingleThreadWeakPtr<RenderBoxModelObject>>& NODELETE firstLetterBoxes()
{
    static NeverDestroyed<SingleThreadWeakHashMap<RenderBlock, SingleThreadWeakPtr<RenderBoxModelObject>>> boxes;
    return boxes;
}

// Whether the box is what a new tree would have for the text: directly before it, with the same number of characters.
static bool isFirstLetterOf(const RenderBoxModelObject& firstLetter, RenderText& text)
{
    auto* remainingText = dynamicDowncast<RenderTextFragment>(text);
    if (!remainingText || remainingText->firstLetter() != &firstLetter)
        return false;
    const RenderObject* next = remainingText->inlineWrapperForDisplayContents();
    if (!next)
        next = remainingText;
    if (firstLetter.nextSibling() != next)
        return false;
    // The length can also change with the locale.
    return firstLetterLength(fullTextOf(*remainingText), remainingText->style().fontDescription().specifiedLocale()) == remainingText->start();
}

void RenderTreeBuilder::FirstLetter::updateAfterDescendants(RenderBlock& block)
{
    if (!block.style().hasPseudoStyle(PseudoElementType::FirstLetter))
        return;

    if (!supportsFirstLetter(block))
        return;

    auto findText = [&]() -> RenderText* {
        auto [firstLetter, firstLetterContainer] = block.firstLetterAndContainer();
        // Other containers are handled when updating their renderers.
        if (&block != firstLetterContainer)
            return nullptr;
        // The text of a counter comes after the tree is built, and is never split.
        auto* text = dynamicDowncast<RenderText>(firstLetter);
        return is<RenderCounter>(text) ? nullptr : text;
    };

    auto* text = findText();
    if (WeakPtr currentBox = firstLetterBoxes().get(block)) {
        // If the box is there already, we just want to update it, unless it does not belong to the first text any more.
        if (text && isFirstLetterOf(*currentBox, *text)) {
            updateStyle(block, *currentBox);
            return;
        }
        joinWithRemainingText(*currentBox);
        text = findText();
    }
    if (!text)
        return;

    // A block around this one, or inside it, can have had its first letter in the same text.
    if (auto* fragment = dynamicDowncast<RenderTextFragment>(*text); fragment && fragment->firstLetter()) {
        joinWithRemainingText(*fragment->firstLetter());
        text = findText();
        if (!text)
            return;
    }
    createRenderers(block, *text);
}

// Undoes the split: <div>BC</div> is "B" in the box of the first letter and "C" beside it, and becomes "BC" again.
void RenderTreeBuilder::FirstLetter::joinWithRemainingText(RenderBoxModelObject& firstLetter)
{
    SingleThreadWeakPtr remainingText = firstLetter.firstLetterRemainingText();
    if (!remainingText) {
        m_builder.destroy(firstLetter, CanCollapseAnonymousBlock::No);
        return;
    }
    auto text = fullTextOf(*remainingText);
    m_builder.destroy(firstLetter, CanCollapseAnonymousBlock::No);
    remainingText->setText(text, true);
    m_builder.normalizeAround(*remainingText);
}

void RenderTreeBuilder::FirstLetter::cleanupOnDestroy(RenderTextFragment& textFragment)
{
    if (!textFragment.firstLetter())
        return;
    m_builder.destroy(*textFragment.firstLetter(), CanCollapseAnonymousBlock::No);
}

void RenderTreeBuilder::FirstLetter::updateStyle(RenderBlock& firstLetterBlock, RenderBoxModelObject& currentFirstLetter)
{
    auto* firstLetter = &currentFirstLetter;
    ASSERT(firstLetter->isFirstLetter());
    ASSERT(firstLetter->isFloating() || firstLetter->isInline());
    if (!firstLetter->parent())
        return;

    auto& firstLetterContainer = *firstLetter->parent();
    auto pseudoStyle = styleForFirstLetter(firstLetterBlock, firstLetterContainer);
    if (!pseudoStyle) {
        ASSERT_NOT_REACHED();
        return;
    }

    if (!Style::determineChanges(firstLetter->style(), *pseudoStyle).contains(Style::Change::Renderer)) {
        firstLetter->setStyle(WTF::move(*pseudoStyle));
        return;
    }

    // The first-letter renderer needs to be replaced. Create a new renderer of the right type.
    RenderPtr<RenderBoxModelObject> newFirstLetter;
    if (pseudoStyle->display() == Style::DisplayType::InlineFlow)
        newFirstLetter = createRenderer<RenderInline>(RenderObject::Type::Inline, protect(firstLetterBlock.document()), WTF::move(*pseudoStyle));
    else
        newFirstLetter = createRenderer<RenderBlockFlow>(RenderObject::Type::BlockFlow, protect(firstLetterBlock.document()), WTF::move(*pseudoStyle));
    newFirstLetter->initializeStyle();
    newFirstLetter->setIsFirstLetter();

    // Move the first letter into the new renderer.
    while (RenderObject* child = firstLetter->firstChild()) {
        auto toMove = m_builder.detach(*firstLetter, *child, WillBeDestroyed::No);
        m_builder.attach(*newFirstLetter, WTF::move(toMove));
    }

    WeakPtr remainingText = firstLetter->firstLetterRemainingText();
    ASSERT(!remainingText || remainingText->isAnonymous() || remainingText->textNode()->renderer() == remainingText);
    WeakPtr nextSibling = firstLetter->nextSibling();
    m_builder.destroy(*firstLetter, CanCollapseAnonymousBlock::No);
    if (remainingText) {
        // Replace the old renderer with the new one.
        remainingText->setFirstLetter(*newFirstLetter);
        newFirstLetter->setFirstLetterRemainingText(*remainingText);
    }
    firstLetterBoxes().set(firstLetterBlock, *newFirstLetter);
    m_builder.attach(firstLetterContainer, WTF::move(newFirstLetter), nextSibling.get());
}

void RenderTreeBuilder::FirstLetter::createRenderers(RenderBlock& firstLetterBlock, RenderText& currentTextChild)
{
    RenderElement* textContentParent = currentTextChild.parent();
    RenderElement* firstLetterContainer = nullptr;
    if (auto* wrapperInlineForDisplayContents = currentTextChild.inlineWrapperForDisplayContents())
        firstLetterContainer = wrapperInlineForDisplayContents->parent();
    else
        firstLetterContainer = textContentParent;
    if (!firstLetterContainer)
        return;
    
    auto pseudoStyle = styleForFirstLetter(firstLetterBlock, *firstLetterContainer);
    if (!pseudoStyle)
        return;

    RenderPtr<RenderBoxModelObject> newFirstLetter;
    if (pseudoStyle->display() == Style::DisplayType::InlineFlow)
        newFirstLetter = createRenderer<RenderInline>(RenderObject::Type::Inline, protect(currentTextChild.document()), WTF::move(*pseudoStyle));
    else
        newFirstLetter = createRenderer<RenderBlockFlow>(RenderObject::Type::BlockFlow, protect(currentTextChild.document()), WTF::move(*pseudoStyle));
    newFirstLetter->initializeStyle();
    newFirstLetter->setIsFirstLetter();

    // The original string is going to be either a generated content string or a DOM node's
    // string. We want the original string before it got transformed in case first-letter has
    // no text-transform or a different text-transform applied to it.
    String oldText = currentTextChild.originalText();
    ASSERT(!oldText.isNull());

    if (!oldText.isEmpty()) {
        unsigned length = firstLetterLength(oldText, currentTextChild.style().fontDescription().specifiedLocale());

        RefPtr textNode = currentTextChild.textNode();
        WeakPtr beforeChild = currentTextChild.nextSibling();
        WeakPtr inlineWrapperForDisplayContents = currentTextChild.inlineWrapperForDisplayContents();
        auto hasInlineWrapperForDisplayContents = inlineWrapperForDisplayContents.get();
        m_builder.destroy(currentTextChild, CanCollapseAnonymousBlock::No);

        // Construct a text fragment for the text after the first letter.
        // This text fragment might be empty.
        RenderPtr<RenderTextFragment> newRemainingText;
        if (textNode) {
            newRemainingText = createRenderer<RenderTextFragment>(*textNode, oldText, length, oldText.length() - length);
            textNode->setRenderer(newRemainingText.get());
        } else
            newRemainingText = createRenderer<RenderTextFragment>(protect(m_builder.m_view.document()), oldText, length, oldText.length() - length);

        RenderTextFragment& remainingText = *newRemainingText;
        ASSERT_UNUSED(hasInlineWrapperForDisplayContents, hasInlineWrapperForDisplayContents == inlineWrapperForDisplayContents.get());
        remainingText.setInlineWrapperForDisplayContents(inlineWrapperForDisplayContents.get());
        m_builder.attach(*textContentParent, WTF::move(newRemainingText), beforeChild.get());

        // FIXME: Make attach the final step so that we don't need to keep firstLetter around.
        auto& firstLetter = *newFirstLetter;
        remainingText.setFirstLetter(firstLetter);
        firstLetterBoxes().set(firstLetterBlock, firstLetter);
        firstLetter.setFirstLetterRemainingText(remainingText);
        m_builder.attach(*firstLetterContainer, WTF::move(newFirstLetter), &remainingText);

        // Construct text fragment for the first letter.
        auto letter = createRenderer<RenderTextFragment>(protect(m_builder.m_view.document()), oldText, 0, length);
        m_builder.attach(firstLetter, WTF::move(letter));
    }
}

};
