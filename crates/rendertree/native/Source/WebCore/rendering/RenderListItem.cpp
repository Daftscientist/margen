/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2018 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Andrew Wellington (proton@wiretapped.net)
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
#include "RenderListItem.h"

#include "ContainerNodeInlines.h"
#include "ElementInlines.h"
#include "ElementTraversal.h"
#include "HTMLOListElement.h"
#include "HTMLUListElement.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderCounter.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include <WebCore/ControlStageState.h>
#include <WebCore/NativeControlStageClients.h>
#include <wtf/StackStats.h>
#include <wtf/StdLibExtras.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderListItem);

RenderListItem::RenderListItem(Element& element, Style::ComputedStyle&& style)
    : RenderBlockFlow(Type::ListItem, element, WTF::move(style))
{
    ASSERT(isRenderListItem());
    setInline(false);
}

RenderListItem::~RenderListItem()
{
    // Do not add any code here. Add it to willBeDestroyed() instead.
    ASSERT(!m_marker);
}

Style::ComputedStyle RenderListItem::computeMarkerStyle() const
{
    auto markerStyle = [&] {
        if (!is<PseudoElement>(element())) {
            if (auto markerStyle = style().pseudoElementStyle({ PseudoElementType::Marker }))
                return Style::ComputedStyle::clone(*markerStyle);
        }

        // The marker always inherits from the list item, regardless of where it might end
        // up (e.g., in some deeply nested line box). See CSS3 spec.
        auto markerStyle = Style::ComputedStyle::create();
        markerStyle.inheritFrom(style());

        // In the case of a ::before or ::after pseudo-element, we manually apply the properties
        // otherwise set in the user-agent stylesheet since we don't support ::before::marker or
        // ::after::marker. See bugs.webkit.org/b/218897.
        auto fontDescription = style().fontDescription();
        fontDescription.setVariantNumericSpacing(FontVariantNumericSpacing::TabularNumbers);
        markerStyle.setFontDescription(WTF::move(fontDescription));
        markerStyle.setUnicodeBidi(UnicodeBidi::Isolate);
        markerStyle.setWhiteSpaceCollapse(WhiteSpaceCollapse::Preserve);
        markerStyle.setTextWrapMode(TextWrapMode::NoWrap);
        markerStyle.setTextTransform({ });
        return markerStyle;
    }();

    // The marker box is a text-decoration boundary: the originating element's text-decoration must
    // not propagate into the marker's generated contents, matching list-style-type markers which are
    // never decorated by the list's text-decoration.
    markerStyle.setTextDecorationLineInEffect(markerStyle.textDecorationLine());

    // text-align neither applies to nor is inherited by ::marker (css-pseudo-4): reset the value
    // inherited from the originating element so it cannot leak into generated marker contents.
    // (list-style-type markers ignore text-align as well.)
    markerStyle.setTextAlign(Style::ComputedStyle::initialTextAlign());
    markerStyle.setTextAlignLast(Style::ComputedStyle::initialTextAlignLast());

    return markerStyle;
}

bool isHTMLListElement(const Node& node)
{
    return isAnyOf<HTMLUListElement, HTMLOListElement>(node);
}

// Returns the enclosing list with respect to the DOM order.
static Element* enclosingList(const RenderListItem& listItem)
{
    SUPPRESS_UNCOUNTED_LOCAL auto* element = listItem.element();
    SUPPRESS_UNCOUNTED_LOCAL auto* pseudoElement = dynamicDowncast<PseudoElement>(element);
    SUPPRESS_UNCOUNTED_LOCAL auto* parent = pseudoElement ? pseudoElement->hostElement() : element->parentElement();
    for (SUPPRESS_UNCOUNTED_LOCAL auto* ancestor = parent; ancestor; ancestor = ancestor->parentElement()) {
        if (isHTMLListElement(*ancestor) || (ancestor->renderer() && ancestor->renderer()->shouldApplyStyleContainment()))
            return ancestor;
    }

    // If there's no actual list element, then the parent element acts as our
    // list for purposes of determining what other list items should be numbered as
    // part of the same list.
    return parent;
}

static RenderListItem* nextListItemHelper(const Element& list, const Element& element)
{
    RefPtr current = &element;
    auto advance = [&] {
        if (!current->renderOrDisplayContentsStyle())
            current = ElementTraversal::nextIncludingPseudoSkippingChildren(*current, &list);
        else
            current = ElementTraversal::nextIncludingPseudo(*current, &list);
    };
    advance();
    while (current) {
        auto* item = dynamicDowncast<RenderListItem>(current->renderer());
        if (!item) {
            advance();
            continue;
        }
        RefPtr otherList = enclosingList(*item);
        if (!otherList) {
            advance();
            continue;
        }

        // This item is part of our current list, so it's what we're looking for.
        if (&list == otherList)
            return item;

        // We found ourself inside another list; skip the rest of its contents.
        current = ElementTraversal::nextIncludingPseudoSkippingChildren(*current, &list);
    }

    return nullptr;
}

static inline RenderListItem* nextListItem(const Element& list, const RenderListItem& item)
{
    return nextListItemHelper(list, protect(*item.element()));
}

static inline RenderListItem* firstListItem(const Element& list)
{
    return nextListItemHelper(list, list);
}

static RenderListItem* previousListItem(const Element& list, const RenderListItem& item)
{
    RefPtr current = item.element();
    auto advance = [&] {
        current = ElementTraversal::previousIncludingPseudo(*current, &list);
    };
    advance();
    while (current) {
        auto* item = dynamicDowncast<RenderListItem>(current->renderer());
        if (!item) {
            advance();
            continue;
        }
        RefPtr otherList = enclosingList(*item);
        if (!otherList) {
            advance();
            continue;
        }

        // This item is part of our current list, so we found what we're looking for.
        if (&list == otherList)
            return item;

        // We found ourself inside another list; skip the rest of its contents by
        // advancing to it. However, since the list itself might be a list item,
        // don't advance past it.
        current = otherList;
    }
    return nullptr;
}

void RenderListItem::updateItemValuesForOrderedList(const HTMLOListElement& list)
{
    // The start and reversed attributes decide what the list resets list-item to, so its counter and those of its
    // items are made anew. They are made again when a marker is laid out.
    RenderCounter::noteScopeChanged();
    if (CheckedPtr listRenderer = list.renderer())
        RenderCounter::destroyCounterNode(*listRenderer, "list-item"_s);
    for (auto* listItem = firstListItem(list); listItem; listItem = nextListItem(list, *listItem))
        listItem->updateValue();

    // The attributes change no style, so there may be no update of the tree that would find out.
    if (CheckedPtr listRenderer = list.renderer(); listRenderer && !listRenderer->renderTreeBeingDestroyed())
        RenderCounter::updateCountersNeedingUpdate(listRenderer->view());
}

unsigned RenderListItem::itemCountForOrderedList(const HTMLOListElement& list)
{
    unsigned itemCount = 0;
    for (auto* listItem = firstListItem(list); listItem; listItem = nextListItem(list, *listItem))
        ++itemCount;
    return itemCount;
}

int RenderListItem::value() const
{
    if (!m_value || m_valueGeneration != RenderCounter::scopeGeneration()) {
        // The marker shows the value of the list-item counter, which the counter tree keeps: the same number
        // that counter(list-item) gives on the item (CSS Lists 3, "The Implicit list-item Counter").
        m_value = RenderCounter::valueOfListItemCounter(const_cast<RenderListItem&>(*this));
        m_valueGeneration = RenderCounter::scopeGeneration();
    }
    return *m_value;
}

void RenderListItem::updateValue()
{
    m_value = std::nullopt;
    if (m_marker)
        m_marker->setNeedsLayoutAndInvalidateContentLogicalWidths();
}

void RenderListItem::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderBlockFlow::styleDidChange(diff, oldStyle);

    if (diff == Style::DifferenceResult::Layout && oldStyle && oldStyle->usedCounterDirectives().map.get("list-item"_s) != style().usedCounterDirectives().map.get("list-item"_s))
        usedCounterDirectivesChanged();
}

void RenderListItem::computeIntrinsicLogicalWidthContributions()
{
    nativeControlLayoutClient(*this).computeIntrinsicLogicalWidthContributions(*this);
}

void RenderListItem::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    nativeControlPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

String RenderListItem::markerTextWithoutSuffix() const
{
    if (!m_marker)
        return { };
    return m_marker->textWithoutSuffix();
}

String RenderListItem::markerTextWithSuffix() const
{
    if (!m_marker)
        return { };
    return m_marker->textWithSuffix();
}

void RenderListItem::usedCounterDirectivesChanged()
{
    if (m_marker)
        m_marker->setNeedsLayoutAndInvalidateContentLogicalWidths();

    updateValue();
    RefPtr list = enclosingList(*this);
    if (!list)
        return;
    auto* item = this;
    while ((item = nextListItem(*list, *item)))
        item->updateValue();
}

void RenderListItem::updateListMarkerNumbers()
{
    // A list item came or went: counters that count down start from a different value now.
    RenderCounter::noteScopeChanged();

    RefPtr list = enclosingList(*this);
    if (!list)
        return;

    if (auto* orderedList = dynamicDowncast<HTMLOListElement>(*list))
        orderedList->itemCountChanged();

    // If an item has been marked for update before, we know that all following items have, too, and the same
    // for the preceding ones. The ones before the item change when the list counts down, as the start does.
    auto* item = this;
    while ((item = nextListItem(*list, *item)) && item->m_value)
        item->updateValue();
    item = this;
    while ((item = previousListItem(*list, *item)) && item->m_value)
        item->updateValue();
}

} // namespace WebCore
