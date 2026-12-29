/**
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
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
#include "RenderTreeBuilderList.h"

#include "RenderBlockFlow.h"
#include "RenderChildIterator.h"
#include "RenderCounter.h"
#include "RenderElementInlines.h"
#include "RenderInline.h"
#include "RenderListMarker.h"
#include "RenderMenuList.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "RenderObjectStyle.h"
#include "RenderTable.h"
#include "RenderText.h"
#include "RenderTreeBuilderGeneratedContent.h"
#include "RenderTreeBuilderMultiColumn.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle.h"
#include "StyleContent.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTreeBuilder::List);

struct LineBoxParentSearchResult {
    CheckedPtr<RenderBlock> parent;
    CheckedPtr<RenderBlock> fallbackParent;
    // FIXME: handle all block level children, not just replaced elements that got blockified.
    bool failedDueToBlockification { false };
};

// Whether this is the marker, or that of a list item around its item. Several items can begin with the same line. The marker of
// the innermost is placed first and stands first, so for its place the others are not there.
static bool isMarkerOrOuterMarker(const RenderObject& renderer, const RenderListMarker& marker)
{
    if (&renderer == &marker)
        return true;
    auto* other = dynamicDowncast<RenderListMarker>(renderer);
    return other && other->listItem() && marker.listItem() && marker.listItem()->isDescendantOf(other->listItem());
}

// An anonymous block that was made for the marker is not content of the list item.
static bool isAnonymousBlockOfMarker(const RenderObject& renderer, const RenderListMarker& marker)
{
    auto* block = dynamicDowncast<RenderBlock>(renderer);
    if (!block || !block->isAnonymousBlock() || !block->firstChild())
        return false;
    for (auto* child = block->firstChild(); child; child = child->nextSibling()) {
        if (!isMarkerOrOuterMarker(*child, marker))
            return false;
    }
    return true;
}

// The block that the content of the list item is in: the item itself, or its columns.
static RenderBlock& contentBlock(RenderListItem& listItem)
{
    if (auto* multiColumnFlow = listItem.multiColumnFlow())
        return *multiColumnFlow;
    return listItem;
}

static bool isContentBlockOfListItem(const RenderBlock& block)
{
    return is<RenderListItem>(block) || (is<RenderMultiColumnFlow>(block) && is<RenderListItem>(block.parent()));
}

static LineBoxParentSearchResult findParentOfEmptyOrFirstLineBox(RenderBlock& blockContainer, const RenderListMarker& marker)
{
    auto inQuirksMode = blockContainer.document().inQuirksMode();
    RenderBlock* fallbackParent = { };
    bool failedDueToBlockification = false;

    for (auto& child : childrenOfType<RenderObject>(blockContainer)) {
        if (isMarkerOrOuterMarker(child, marker) || isAnonymousBlockOfMarker(child, marker))
            continue;

        if (child.isInline()) {
            // Continue searching past empty inlines (e.g., <a id="anchor"></a>) — the remaining checks below
            // assume block-level children, and an inline falling through would falsely trigger failedDueToBlockification.
            if (is<RenderInline>(child) && isEmptyInline(downcast<RenderInline>(child))) {
                fallbackParent = &blockContainer;
                continue;
            }
            if (auto* counter = dynamicDowncast<RenderCounter>(child)) {
                if (counter->showsNothing())
                    continue;
            } else if (auto* text = dynamicDowncast<RenderText>(child); text && text->containsOnlyCollapsibleWhitespace())
                continue;
            return { &blockContainer, { }, false };
        }

        if (child.isFloating() || child.isOutOfFlowPositioned() || is<RenderMenuList>(child))
            continue;

        if (auto* renderBox = dynamicDowncast<RenderBox>(child); renderBox && renderBox->isWritingModeRoot())
            break;

        if (isContentBlockOfListItem(blockContainer) && inQuirksMode && child.node() && isHTMLListElement(*child.node()))
            break;

        if (!is<RenderBlock>(child) || is<RenderTable>(child) || child.style().display() == Style::DisplayType::BlockRuby) {
            failedDueToBlockification = true;
            break;
        }

        auto& blockChild = downcast<RenderBlock>(child);
        auto nestedResult = findParentOfEmptyOrFirstLineBox(blockChild, marker);
        if (nestedResult.parent) {
            // Finding a line box parent is mutually exclusive with blockification failure.
            ASSERT(!nestedResult.failedDueToBlockification);
            return { nestedResult.parent, { }, false };
        }

        // Propagate the blockification failure bit from nested searches so that we know whether the search failed due to blockification or because there was no inline content.
        failedDueToBlockification |= nestedResult.failedDueToBlockification;

        if (!fallbackParent) {
            if (nestedResult.fallbackParent)
                fallbackParent = nestedResult.fallbackParent;
            else if (auto* firstInFlowChild = blockChild.firstInFlowChild(); !firstInFlowChild || isMarkerOrOuterMarker(*firstInFlowChild, marker))
                fallbackParent = &blockChild;
        }
    }

    return { { }, fallbackParent, failedDueToBlockification };
}

struct MarkerParentSearchResult {
    CheckedPtr<RenderBlock> parent;
    bool shouldCollapseAnonymousBlockParent { false };
};

// The marker may already have a place. The answer is the same as if it had none.
static MarkerParentSearchResult parentCandidateForMarker(RenderListItem& listItemRenderer, const RenderListMarker& marker)
{
    auto& container = contentBlock(listItemRenderer);
    if (marker.isInside()) {
        auto* firstContent = container.firstChild();
        while (firstContent && (isMarkerOrOuterMarker(*firstContent, marker) || isAnonymousBlockOfMarker(*firstContent, marker)))
            firstContent = firstContent->nextSibling();
        if (auto* firstBlock = dynamicDowncast<RenderBlock>(firstContent); firstBlock && !firstBlock->isAnonymous())
            return { };
        auto result = findParentOfEmptyOrFirstLineBox(container, marker);
        return { result.parent, false };
    }
    auto result = findParentOfEmptyOrFirstLineBox(container, marker);
    return { result.parent ? result.parent : result.fallbackParent, result.failedDueToBlockification };
}

static RenderObject* firstNonMarkerChild(RenderBlock& parent)
{
    RenderObject* child = parent.firstChild();
    while (is<RenderListMarker>(child))
        child = child->nextSibling();
    return child;
}

RenderTreeBuilder::List::List(RenderTreeBuilder& builder)
    : m_builder(builder)
{
}

void RenderTreeBuilder::List::updateItemMarker(RenderListItem& listItemRenderer)
{
    auto& style = listItemRenderer.style();

    if (listItemRenderer.element() && listItemRenderer.element()->hasTagName(HTMLNames::fieldsetTag)) {
        if (auto* marker = listItemRenderer.markerRenderer())
            m_builder.destroy(*marker);
        return;
    }

    auto newStyle = listItemRenderer.computeMarkerStyle();
    auto markerContentEnabled = listItemRenderer.document().settings().cssMarkerContentEnabled();
    auto markerHasContent = markerContentEnabled && newStyle.content().isData();

    // css-content-3: `content: none` on the ::marker suppresses the marker box entirely, regardless
    // of list-style-type/image. Otherwise (css-lists-3 §3.3) a non-normal `content` generates the
    // marker box even without a list-style-image/type; only suppress when there is nothing to show.
    // (Gated on the CSSMarkerContent feature; when disabled, `content` on ::marker is ignored.)
    RefPtr styleImage = style.listStyleImage().tryStyleImage();
    auto hasListStyle = !style.listStyleType().isNone() || (styleImage && !styleImage->errorOccurred());
    if ((markerContentEnabled && newStyle.content().isNone()) || (!markerHasContent && !hasListStyle)) {
        if (auto* marker = listItemRenderer.markerRenderer())
            m_builder.destroy(*marker);
        return;
    }

    if (auto* markerRenderer = listItemRenderer.markerRenderer()) {
        auto contentChanged = markerRenderer->style().content() != newStyle.content();
        // Tear down any existing generated content while the current style still permits children:
        // setStyle below may flip canHaveChildren() to false (content: normal/none), and destroying
        // the container afterwards would trip the detach assertion.
        if (contentChanged) {
            if (auto* existingContainer = markerRenderer->contentContainer())
                m_builder.destroy(*existingContainer);
        }
        markerRenderer->setStyle(WTF::move(newStyle));
        if (contentChanged) {
            if (markerHasContent)
                buildMarkerContentRenderers(*markerRenderer);
        } else if (auto* container = markerRenderer->contentContainer()) {
            // Content unchanged but other style changed: refresh the generated image/quote children
            // (RenderText/RenderCounter are handled by propagateStyleToAnonymousChildren on setStyle).
            RenderTreeBuilderGeneratedContent::updateStyleForContentRenderers(*container, markerRenderer->style());
        }
        if (!markerRenderer->parent()) {
            ASSERT_NOT_REACHED();
            return;
        }
        if (!isInPlace(listItemRenderer, *markerRenderer))
            placeMarker(listItemRenderer, detachMarker(*markerRenderer));
        else {
            auto searchResult = parentCandidateForMarker(listItemRenderer, *markerRenderer);
            markerRenderer->setShouldCollapseAnonymousBlockParent(!searchResult.parent && searchResult.shouldCollapseAnonymousBlockParent);
        }
        return;
    }

    RenderPtr<RenderListMarker> newMarkerRenderer = WebCore::createRenderer<RenderListMarker>(listItemRenderer, WTF::move(newStyle));
    newMarkerRenderer->initializeStyle();
    listItemRenderer.setMarkerRenderer(*newMarkerRenderer);
    placeMarker(listItemRenderer, WTF::move(newMarkerRenderer));

    if (markerHasContent)
        buildMarkerContentRenderers(*listItemRenderer.markerRenderer());
}

// Whether the marker is where a new tree would have it: first in the block that has the first line of the list item, or else
// first in the list item, in an anonymous block of its own when there are blocks beside it.
bool RenderTreeBuilder::List::isInPlace(RenderListItem& listItemRenderer, const RenderListMarker& marker)
{
    auto& container = contentBlock(listItemRenderer);
    auto searchResult = parentCandidateForMarker(listItemRenderer, marker);
    // Only the markers of items inside this one stand before it.
    for (auto* previous = marker.previousSibling(); previous; previous = previous->previousSibling()) {
        if (!is<RenderListMarker>(*previous) || isMarkerOrOuterMarker(*previous, marker))
            return false;
    }
    if (searchResult.parent && searchResult.parent != &container)
        return marker.parent() == searchResult.parent.get();
    if (container.childrenInline())
        return marker.parent() == &container;
    return container.firstChild() == marker.parent() && isAnonymousBlockOfMarker(*marker.parent(), marker);
}

void RenderTreeBuilder::List::placeMarker(RenderListItem& listItemRenderer, RenderPtr<RenderObject> marker)
{
    CheckedRef markerRenderer = downcast<RenderListMarker>(*marker);
    auto searchResult = parentCandidateForMarker(listItemRenderer, markerRenderer);
    auto& parent = searchResult.parent ? *searchResult.parent : contentBlock(listItemRenderer);
    m_builder.attach(parent, WTF::move(marker), firstNonMarkerChild(parent));
    // For outside markers, if the search failed because a flex/grid container blockified a replaced
    // child (e.g., <img>), we should collapse the anonymous block's height so it doesn't inflate the list item.
    markerRenderer->setShouldCollapseAnonymousBlockParent(!searchResult.parent && searchResult.shouldCollapseAnonymousBlockParent);
}

// Takes the marker out of the tree, and leaves what was around it as if the marker had not been there.
RenderPtr<RenderObject> RenderTreeBuilder::List::detachMarker(RenderListMarker& marker)
{
    auto& parent = *marker.parent();
    SingleThreadWeakPtr<RenderBlockFlow> blockWithColumns;
    if (auto* columns = dynamicDowncast<RenderMultiColumnFlow>(parent.enclosingFragmentedFlow()))
        blockWithColumns = columns->multiColumnBlockFlow();
    auto detachedMarker = m_builder.detach(parent, marker, WillBeDestroyed::No, CanCollapseAnonymousBlock::No);
    if (parent.isAnonymousBlock()) {
        if (auto* firstChild = parent.firstChild())
            m_builder.normalizeAround(*firstChild);
        else {
            SingleThreadWeakPtr previousSibling = parent.previousSibling();
            SingleThreadWeakPtr nextSibling = parent.nextSibling();
            m_builder.destroy(parent, CanCollapseAnonymousBlock::No);
            m_builder.normalizeAfterRemovalBetween(previousSibling.get(), nextSibling.get());
        }
    }
    // Columns that had nothing but the marker.
    if (blockWithColumns)
        m_builder.multiColumnBuilder().updateAfterDescendants(*blockWithColumns);
    return detachedMarker;
}

void RenderTreeBuilder::List::buildMarkerContentRenderers(RenderListMarker& marker)
{
    ASSERT(marker.style().content().isData());
    ASSERT(!marker.contentContainer());

    // css-lists-3 §3.3 generates the marker contents "exactly as for ::before": an anonymous
    // inline-block box holding the content list (strings, images, counters, quotes). The marker
    // (RenderListMarker) lays this box out and paints it as a single atomic inline.
    auto containerStyle = Style::ComputedStyle::createAnonymousStyleWithDisplay(marker.style(), Style::DisplayType::InlineFlowRoot);
    auto newContainer = WebCore::createRenderer<RenderBlockFlow>(RenderObject::Type::BlockFlow, marker.document(), WTF::move(containerStyle));
    newContainer->initializeStyle();
    CheckedRef container = *newContainer;
    m_builder.attach(marker, WTF::move(newContainer));

    RenderTreeBuilderGeneratedContent::createContentRenderers(m_builder, container.get(), marker.style(), PseudoElementType::Marker);
}

}
