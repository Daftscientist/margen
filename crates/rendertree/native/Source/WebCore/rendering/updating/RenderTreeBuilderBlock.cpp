/*
 * Copyright (C) 2017-2024 Apple Inc. All rights reserved.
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
#include "RenderTreeBuilderBlock.h"

#include "RenderBlockInlines.h"
#include "RenderButton.h"
#include "RenderChildIterator.h"
#include "RenderListMarker.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderTextControl.h"
#include "RenderTreeBuilderMultiColumn.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTreeBuilder::Block);

static void moveAllChildrenToInternal(RenderBoxModelObject& from, RenderElement& newParent)
{
    while (from.firstChild())
        newParent.attachRendererInternal(from.detachRendererInternal(*from.firstChild()), &from);
}

static bool NODELETE canDropAnonymousBlock(const RenderBlock& anonymousBlock)
{
    if (anonymousBlock.beingDestroyed())
        return false;
    return true;
}

static bool canMergeContiguousAnonymousBlocks(const RenderObject& rendererToBeRemoved, const RenderObject* previous, const RenderObject* next, const RenderObject*)
{
    ASSERT(!rendererToBeRemoved.renderTreeBeingDestroyed());

    if (rendererToBeRemoved.isInline())
        return false;

    if (previous) {
        auto* previousBlock = dynamicDowncast<RenderBlock>(*previous);
        if (!previousBlock || !previousBlock->isAnonymousBlock() || !canDropAnonymousBlock(*previousBlock))
            return false;
    }

    if (next) {
        auto* nextBlock = dynamicDowncast<RenderBlock>(*next);
        if (!nextBlock || !nextBlock->isAnonymousBlock() || !canDropAnonymousBlock(*nextBlock))
            return false;
    }

    return true;
}

RenderTreeBuilder::Block::Block(RenderTreeBuilder& builder)
    : m_builder(builder)
    , m_buildsSimpleAnonymousBlocks(!builder.view().settings().anonymousBlockGenerationDisabled())
{
}

struct ParentAndBeforeChild {
    RenderElement* parent { nullptr };
    RenderObject* beforeChild { nullptr };
};
static std::optional<ParentAndBeforeChild> findParentAndBeforeChildForNonSibling(RenderBlock& parent, const RenderObject& child, RenderObject& beforeChild)
{
    auto* beforeChildContainer = beforeChild.parent();
    while (beforeChildContainer->parent() != &parent)
        beforeChildContainer = beforeChildContainer->parent();

    ASSERT(beforeChildContainer);
    if (!beforeChildContainer || !beforeChildContainer->isAnonymous())
        return { };

    if (beforeChildContainer->isInline() && child.isInline()) {
        // The before child happens to be a block level box wrapped in an anonymous inline-block in an inline context (e.g. ruby).
        // Let's attach this new child before the anonymous inline-block wrapper.
        ASSERT(beforeChildContainer->isNonReplacedAtomicInlineLevelBox());
        return ParentAndBeforeChild { &parent, beforeChildContainer };
    }
    RELEASE_ASSERT_WITH_SECURITY_IMPLICATION(!beforeChildContainer->isInline() || beforeChildContainer->isRenderTable());

    // If the requested beforeChild is not one of our children, then this is because
    // there is an anonymous container within this object that contains the beforeChild.
    auto& beforeChildAnonymousContainer = *beforeChildContainer;
    if (beforeChildAnonymousContainer.isAnonymousBlock()) {
        auto mayUseBeforeChildContainerAsParent = [&] {
            auto isFlexOrGridItemContainer = [&] {
                if (auto* renderBox = dynamicDowncast<RenderBox>(beforeChildAnonymousContainer))
                    return renderBox->isFlexItemIncludingDeprecated() || renderBox->isGridItem();
                return false;
            };
            if (child.isOutOfFlowPositioned() && isFlexOrGridItemContainer()) {
                // Do not try to move an out-of-flow block box under an anonymous flex/grid item. It should stay a direct child of the flex/grid container.
                // https://www.w3.org/TR/css-flexbox-1/#abspos-items
                // As it is out-of-flow, an absolutely-positioned child of a flex container does not participate in flex layout.
                // The static position of an absolutely-positioned child of a flex container is determined such that the
                // child is positioned as if it were the sole flex item in the flex container,
                return false;
            }
            return child.isInline() || beforeChildAnonymousContainer.firstChild() != &beforeChild;
        };
        if (mayUseBeforeChildContainerAsParent())
            return ParentAndBeforeChild { &beforeChildAnonymousContainer, &beforeChild };
        // In the middle of the item: the text on each side of the box is an item of its own.
        if (beforeChildAnonymousContainer.firstChild() != &beforeChild)
            return ParentAndBeforeChild { };
        return ParentAndBeforeChild { &parent, beforeChild.parent() };
    }

    ASSERT(beforeChildAnonymousContainer.isRenderTable());
    if (child.isTablePart()) {
        // Insert into the anonymous table.
        return ParentAndBeforeChild { &beforeChildAnonymousContainer, &beforeChild };
    }

    // parent needs splitting.
    return ParentAndBeforeChild { };
}

void RenderTreeBuilder::Block::attach(RenderBlock& parent, RenderPtr<RenderObject> child, RenderObject* beforeChild)
{
    auto parentAndBeforeChildMayNeedAdjustment = beforeChild && beforeChild->parent() != &parent;
    if (parentAndBeforeChildMayNeedAdjustment) {
        if (auto parentAndBeforeChild = findParentAndBeforeChildForNonSibling(parent, *child, *beforeChild)) {
            if (parentAndBeforeChild->parent) {
                m_builder.attach(*parentAndBeforeChild->parent, WTF::move(child), parentAndBeforeChild->beforeChild);
                return;
            }
            beforeChild = m_builder.splitAnonymousBoxesAroundChild(parent, *beforeChild);
            RELEASE_ASSERT_WITH_SECURITY_IMPLICATION(beforeChild->parent() == &parent);
        }
    }

    auto shouldBuildAnonymousBlock = [&] {
        constexpr auto parentRequiresAnonymousBlock = EnumSet {
            Style::DisplayType::BlockFlex,
            Style::DisplayType::InlineFlex,
            Style::DisplayType::BlockDeprecatedFlex,
            Style::DisplayType::InlineDeprecatedFlex,
            Style::DisplayType::BlockGrid,
            Style::DisplayType::InlineGrid
        };
        return m_buildsSimpleAnonymousBlocks || parentRequiresAnonymousBlock.contains(parent.style().display().value);
    };

    if (!shouldBuildAnonymousBlock()) {
        if (!parent.firstChild())
            parent.setChildrenInline(child->isInline());
        else if (child->isInline())
            parent.setChildrenInline(true);
        m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);
        return;
    }

    if (child->isFloatingOrOutOfFlowPositioned()) {
        if (parent.childrenInline() || is<RenderFlexibleBox>(parent) || parent.isRenderGrid()) {
            m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);
            return;
        }
        // In case of sibling block box(es), let's check if we can add this out of flow/floating box under a previous sibling anonymous block.
        auto* previousSiblingBlock = dynamicDowncast<RenderBlock>(beforeChild ? beforeChild->previousSibling() : parent.lastChild());
        if (!previousSiblingBlock || !previousSiblingBlock->isAnonymousBlock()) {
            m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);
            return;
        }
        m_builder.attach(*previousSiblingBlock, WTF::move(child));
        return;
    }

    // Parent and inflow child match.
    if ((parent.childrenInline() && child->isInline()) || (!parent.childrenInline() && !child->isInline()))
        return m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);

    // Inline parent with block child.
    if (parent.childrenInline()) {
        ASSERT(!child->isInline() && !child->isFloatingOrOutOfFlowPositioned());
        // A block has to either have all of its children inline, or all of its children as blocks.
        // So, if our children are currently inline and a block child has to be inserted, we move all our
        // inline children into anonymous block boxes.
        // This is a block with inline content. Wrap the inline content in anonymous blocks.
        m_builder.createAnonymousWrappersForInlineContent(parent, beforeChild);
        if (beforeChild && beforeChild->parent() != &parent) {
            beforeChild = beforeChild->parent();
            ASSERT(is<RenderBlock>(*beforeChild) && downcast<RenderBlock>(*beforeChild).isAnonymousBlock());
            ASSERT(beforeChild->parent() == &parent);
        }
        m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);

        if (is<RenderBlock>(parent.parent()) && parent.isAnonymousBlock())
            removeLeftoverAnonymousBlock(parent);
        return;
    }

    // Block parent with inline child.
    // If we're inserting an inline child but all of our children are blocks, then we have to make sure
    // it is put into an anomyous block box. We try to use an existing anonymous box if possible, otherwise
    // a new one is created and inserted into our list of children in the appropriate position.
    auto* previousSibling = beforeChild ? beforeChild->previousSibling() : parent.lastChild();
    if (auto* previousBlock = dynamicDowncast<RenderBlock>(previousSibling); previousBlock && previousBlock->isAnonymousBlock()) {
        m_builder.attach(*previousBlock, WTF::move(child));
        return;
    }

    // No suitable existing anonymous box - create a new one.
    auto newBox = Block::createAnonymousBlockWithStyle(protect(parent.document()), parent.style());
    auto& box = *newBox;
    m_builder.attachToRenderElement(parent, WTF::move(newBox), beforeChild);
    m_builder.attach(box, WTF::move(child));
}

void RenderTreeBuilder::Block::childBecameNonInline(RenderBlock& parent, RenderElement&)
{
    m_builder.createAnonymousWrappersForInlineContent(parent);
    if (parent.isAnonymousBlock() && is<RenderBlock>(parent.parent()))
        removeLeftoverAnonymousBlock(parent);
    // parent may be dead here
}

void RenderTreeBuilder::Block::removeLeftoverAnonymousBlock(RenderBlock& anonymousBlock)
{
    ASSERT(anonymousBlock.isAnonymousBlock());
    ASSERT(!anonymousBlock.childrenInline());
    ASSERT(anonymousBlock.parent());

    if (anonymousBlock.beingDestroyed())
        return;

    auto* parent = anonymousBlock.parent();
    if (isAnyOf<RenderButton, RenderTextControl>(*parent))
        return;

    m_builder.removeFloatingObjects(anonymousBlock);
    // FIXME: This should really just be a moveAllChilrenTo (see webkit.org/b/182495)
    moveAllChildrenToInternal(anonymousBlock, *parent);
    auto toBeDestroyed = m_builder.detachFromRenderElement(*parent, anonymousBlock, WillBeDestroyed::Yes);
    // anonymousBlock is dead here.
}

RenderPtr<RenderObject> RenderTreeBuilder::Block::detach(RenderBlock& parent, RenderObject& child, RenderTreeBuilder::WillBeDestroyed willBeDestroyed, CanCollapseAnonymousBlock canCollapseAnonymousBlock)
{
    // No need to waste time in merging or removing empty anonymous blocks.
    // We can just bail out if our document is getting destroyed.
    if (parent.renderTreeBeingDestroyed())
        return m_builder.detachFromRenderElement(parent, child, willBeDestroyed);

    // If this child is a block, and if our previous and next siblings are both anonymous blocks
    // with inline content, then we can fold the inline content back together.
    WeakPtr previousSibling = child.previousSibling();
    WeakPtr nextSibling = child.nextSibling();
    bool canMergeAnonymousBlocks = canCollapseAnonymousBlock == CanCollapseAnonymousBlock::Yes && canMergeContiguousAnonymousBlocks(child, previousSibling.get(), nextSibling.get(), m_builder.m_anonymousDestroyRoot.get());

    auto takenChild = m_builder.detachFromRenderElement(parent, child, willBeDestroyed);

    if (canCollapseAnonymousBlock == CanCollapseAnonymousBlock::Yes && previousSibling && nextSibling) {
        // When removing a block between an anonymous block and a float, the float should be reparented into the anonymous block
        // (matching the attach logic in RenderBlock::addChildIgnoringContinuation).
        auto moveFloatsUnderAnonymousBlockIfApplicable = [&] {
            CheckedPtr previousBlock = dynamicDowncast<RenderBlock>(previousSibling.get());
            if (!previousBlock || !previousBlock->isAnonymousBlock())
                return;
            while (nextSibling && nextSibling->isFloating()) {
                auto* floatToMove = nextSibling.get();
                nextSibling = floatToMove->nextSibling();
                m_builder.move(parent, *previousBlock, *floatToMove, RenderTreeBuilder::NormalizeAfterInsertion::No);
            }
        };
        moveFloatsUnderAnonymousBlockIfApplicable();
    }

    if (canMergeAnonymousBlocks && previousSibling && nextSibling) {
        auto& previousBlock = downcast<RenderBlock>(*previousSibling);
        auto& nextBlock = downcast<RenderBlock>(*nextSibling);

        previousBlock.setNeedsLayoutAndInvalidateContentLogicalWidths();
        if (previousBlock.childrenInline() != nextBlock.childrenInline()) {
            auto& inlineChildrenBlock = previousBlock.childrenInline() ? previousBlock : nextBlock;
            auto& blockChildrenBlock = previousBlock.childrenInline() ? nextBlock : previousBlock;

            // Place the inline children block inside of the block children block instead of deleting it.
            // In order to reuse it, we have to reset it to just be a generic anonymous block. Make sure
            // to clear out inherited column properties by just making a new style, and to also clear the
            // column span flag if it is set.
            // Cache this value as it might get changed in setStyle() call.
            inlineChildrenBlock.setStyle(Style::ComputedStyle::createAnonymousStyleWithDisplay(parent.style(), Style::DisplayType::BlockFlow));
            auto blockToMove = m_builder.detachFromRenderElement(parent, inlineChildrenBlock, WillBeDestroyed::No);

            // Now just put the inlineChildrenBlock inside the blockChildrenBlock.
            RenderObject* beforeChild = &previousBlock == &inlineChildrenBlock ? blockChildrenBlock.firstChild() : nullptr;
            m_builder.attachToRenderElementInternal(blockChildrenBlock, WTF::move(blockToMove), beforeChild);
            nextBlock.setNeedsLayoutAndInvalidateContentLogicalWidths();

            // inlineChildrenBlock got reparented to blockChildrenBlock, so it is no longer a child
            // of "this". we null out previousSibling or nextSibling so that is not used later in the function.
            if (&inlineChildrenBlock == &previousBlock)
                previousSibling = { };
            else
                nextSibling = { };
        } else {
            // Take all the children out of the |nextSibling| block and put them in
            // the |previousSibling| block.
            m_builder.moveAllChildrenIncludingFloats(nextBlock, previousBlock, RenderTreeBuilder::NormalizeAfterInsertion::No);

            // Delete the now-empty block's lines and nuke it.
            if (CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(nextBlock))
                blockFlow->invalidateLineLayout(RenderBlockFlow::InvalidationReason::InternalMove);
            m_builder.destroy(nextBlock);
            nextSibling = { };
        }
    }

    if (canCollapseAnonymousBlock == CanCollapseAnonymousBlock::Yes && parent.canDropAnonymousBlockChild()) {
        RenderObject* child = previousSibling ? previousSibling.get() : nextSibling.get();
        if (canMergeAnonymousBlocks && child && !child->previousSibling() && !child->nextSibling()) {
            // The removal has knocked us down to containing only a single anonymous box. We can pull the content right back up into our box.
            dropAnonymousBoxChild(parent, downcast<RenderBlock>(*child));
        } else {
            auto anonymousBlock = [&]() -> RenderBlock* {
                if (!previousSibling && !nextSibling)
                    return { };
                if (auto* previousBlock = dynamicDowncast<RenderBlock>(previousSibling.get()); previousBlock && previousBlock->isAnonymousBlock())
                    return previousBlock;
                if (auto* nextBlock = dynamicDowncast<RenderBlock>(nextSibling.get()); nextBlock && nextBlock->isAnonymousBlock())
                    return nextBlock;
                return { };
            };

            if (auto* anonBlock = anonymousBlock(); anonBlock && canDropAnonymousBlock(*anonBlock)) {
                bool dropAnonymousBlock = true;
                for (auto& sibling : childrenOfType<RenderObject>(parent)) {
                    if (&sibling == anonBlock)
                        continue;
                    if (!sibling.isFloating()) {
                        dropAnonymousBlock = false;
                        break;
                    }
                }
                if (dropAnonymousBlock)
                    dropAnonymousBoxChild(parent, *anonBlock);
            }
        }
    }

    if (!parent.firstChild()) {
        // If this was our last child be sure to clear out our line boxes.
        if (CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(parent); blockFlow && blockFlow->childrenInline())
            blockFlow->invalidateLineLayout(RenderBlockFlow::InvalidationReason::InternalMove);
    }
    return takenChild;
}

void RenderTreeBuilder::Block::dropAnonymousBoxChild(RenderBlock& parent, RenderBlock& child)
{
    parent.setNeedsLayoutAndInvalidateContentLogicalWidths();
    parent.setChildrenInline(child.childrenInline());

    // FIXME: This should really just be a moveAllChilrenTo (see webkit.org/b/182495)
    moveAllChildrenToInternal(child, parent);
    auto toBeDeleted = m_builder.detachFromRenderElement(parent, child, WillBeDestroyed::Yes);

    // Delete the now-empty block's lines and nuke it.
    if (CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(parent))
        blockFlow->invalidateLineLayout(RenderBlockFlow::InvalidationReason::InternalMove);
}

// The anonymous block around a run of inline content between blocks.
static RenderBlockFlow* anonymousBlockOfInlineContent(RenderObject& renderer)
{
    auto* block = dynamicDowncast<RenderBlockFlow>(renderer);
    if (!block || !block->isAnonymousBlock() || !block->childrenInline() || block->beingDestroyed())
        return nullptr;
    return block;
}

// Whether a child of a block container is part of a run of inline content: everything but a block in the flow is.
static bool isPartOfInlineRun(RenderObject& renderer)
{
    return renderer.isInline() || renderer.isFloatingOrOutOfFlowPositioned() || anonymousBlockOfInlineContent(renderer);
}

// Inline content needs an anonymous block when there are blocks beside it. A box out of the flow does not, except for a
// floating first letter, which was made from a text.
static bool needsAnonymousBlockBesideBlocks(const RenderObject& renderer)
{
    if (!renderer.isFloatingOrOutOfFlowPositioned())
        return true;
    auto* box = dynamicDowncast<RenderElement>(renderer);
    return box && box->isFirstLetter();
}

void RenderTreeBuilder::Block::normalizeInlineContentAround(RenderObject& child)
{
    if (!m_buildsSimpleAnonymousBlocks || child.renderTreeBeingDestroyed())
        return;

    auto* member = &child;
    // A box that spans columns is beside the columns, and a placeholder has its place in the content.
    if (auto* container = dynamicDowncast<RenderBlockFlow>(child.parent()); container && container->multiColumnFlow()) {
        auto* box = dynamicDowncast<RenderBox>(child);
        member = box ? container->multiColumnFlow()->findColumnSpannerPlaceholder(*box) : nullptr;
        if (!member)
            return;
    }
    if (member->parent() && anonymousBlockOfInlineContent(*member->parent()))
        member = member->parent();

    auto* parent = dynamicDowncast<RenderBlockFlow>(member->parent());
    // Inline children stand in their parent directly, so there is nothing to put right.
    if (!parent || parent->childrenInline() || parent->multiColumnFlow() || RenderTreeBuilder::isRebuildRootForChildren(*parent))
        return;

    if (isPartOfInlineRun(*member)) {
        normalizeInlineRun(*parent, *member);
        return;
    }

    // A block. It separates two runs.
    if (auto* previous = member->previousSibling(); previous && isPartOfInlineRun(*previous))
        normalizeInlineRun(*parent, *previous);
    if (auto* next = member->nextSibling(); next && isPartOfInlineRun(*next))
        normalizeInlineRun(*parent, *next);
}

void RenderTreeBuilder::Block::moveOutOfAnonymousBlock(RenderBlockFlow& parent, RenderBlockFlow& anonymousBlock, RenderObject* beforeChild, const RenderObject* childToLeave)
{
    for (auto* child = anonymousBlock.firstChild(); child;) {
        auto* next = child->nextSibling();
        if (child != childToLeave)
            m_builder.move(anonymousBlock, parent, *child, beforeChild, NormalizeAfterInsertion::No);
        child = next;
    }
}

// What a new tree has for the content between two blocks of a container, where every child is attached after the last one:
//
// - With no block in the container, all of the content stands in the container directly.
// - Before the first block, all of the content is in one anonymous block. The block wraps what is there when it is attached.
//   Boxes out of the flow alone need no anonymous block.
// - After a block, boxes out of the flow stand in the container directly, up to the first inline content. That and
//   everything after it is in one anonymous block.
//
// A list marker is attached last, by the list builder. At the start of a list item it can have an anonymous block of its own.
void RenderTreeBuilder::Block::normalizeInlineRun(RenderBlockFlow& parent, RenderObject& member)
{
    auto* firstMember = &member;
    while (firstMember->previousSibling() && isPartOfInlineRun(*firstMember->previousSibling()))
        firstMember = firstMember->previousSibling();
    auto* lastMember = &member;
    while (lastMember->nextSibling() && isPartOfInlineRun(*lastMember->nextSibling()))
        lastMember = lastMember->nextSibling();

    bool isBeforeFirstBlock = !firstMember->previousSibling();
    bool hasNoBlock = isBeforeFirstBlock && !lastMember->nextSibling();

    Vector<RenderBlockFlow*, 4> anonymousBlocks;
    Vector<RenderObject*, 16> content;
    RenderObject* firstInlineContent = nullptr;
    RenderObject* marker = nullptr;
    auto addContent = [&](RenderObject& renderer) {
        content.append(&renderer);
        if (isBeforeFirstBlock && is<RenderListMarker>(renderer))
            marker = &renderer;
        else if (!firstInlineContent && needsAnonymousBlockBesideBlocks(renderer))
            firstInlineContent = &renderer;
    };
    for (auto* current = firstMember; ; current = current->nextSibling()) {
        if (auto* anonymousBlock = anonymousBlockOfInlineContent(*current)) {
            anonymousBlocks.append(anonymousBlock);
            for (auto* child = anonymousBlock->firstChild(); child; child = child->nextSibling())
                addContent(*child);
        } else
            addContent(*current);
        if (current == lastMember)
            break;
    }

    auto invalidate = [&](RenderBlockFlow& block) {
        block.setNeedsLayoutAndInvalidateContentLogicalWidths();
        block.invalidateLineLayout(RenderBlockFlow::InvalidationReason::InternalMove);
    };
    auto destroyAnonymousBlock = [&](RenderBlockFlow& anonymousBlock) {
        ASSERT(!anonymousBlock.firstChild());
        m_builder.removeFloatingObjects(anonymousBlock);
        anonymousBlock.invalidateLineLayout(RenderBlockFlow::InvalidationReason::InternalMove);
        m_builder.destroy(anonymousBlock, CanCollapseAnonymousBlock::No);
    };

    if (hasNoBlock) {
        for (auto* anonymousBlock : anonymousBlocks) {
            moveOutOfAnonymousBlock(parent, *anonymousBlock, anonymousBlock);
            destroyAnonymousBlock(*anonymousBlock);
        }
        parent.setChildrenInline(true);
        invalidate(parent);
        return;
    }

    if (!firstInlineContent) {
        for (auto* anonymousBlock : anonymousBlocks) {
            if (marker && marker->parent() == anonymousBlock) {
                if (marker->previousSibling() || marker->nextSibling()) {
                    moveOutOfAnonymousBlock(parent, *anonymousBlock, anonymousBlock->nextSibling(), marker);
                    invalidate(*anonymousBlock);
                }
                continue;
            }
            moveOutOfAnonymousBlock(parent, *anonymousBlock, anonymousBlock);
            destroyAnonymousBlock(*anonymousBlock);
        }
        return;
    }

    auto* firstInAnonymousBlock = isBeforeFirstBlock ? content.first() : firstInlineContent;
    auto* target = anonymousBlockOfInlineContent(*firstInlineContent->parent());
    if (target && anonymousBlocks.size() == 1 && target == lastMember && target->firstChild() == firstInAnonymousBlock)
        return;

    if (!target) {
        auto newBlock = createAnonymousBlockWithStyle(protect(parent.document()), parent.style());
        target = newBlock.get();
        m_builder.attachToRenderElementInternal(parent, WTF::move(newBlock), firstInlineContent);
    }

    auto* firstChildOfTarget = target->firstChild();
    bool isInAnonymousBlock = false;
    bool isAfterChildrenOfTarget = false;
    for (auto* renderer : content) {
        isInAnonymousBlock |= renderer == firstInAnonymousBlock;
        auto& currentParent = downcast<RenderBoxModelObject>(*renderer->parent());
        if (!isInAnonymousBlock) {
            if (&currentParent != &parent)
                m_builder.move(currentParent, parent, *renderer, &currentParent, NormalizeAfterInsertion::No);
            continue;
        }
        if (&currentParent == target) {
            isAfterChildrenOfTarget = true;
            continue;
        }
        m_builder.move(currentParent, *target, *renderer, isAfterChildrenOfTarget ? nullptr : firstChildOfTarget, NormalizeAfterInsertion::No);
    }
    for (auto* anonymousBlock : anonymousBlocks) {
        if (anonymousBlock != target)
            destroyAnonymousBlock(*anonymousBlock);
    }
    invalidate(*target);
}

RenderPtr<RenderObject> RenderTreeBuilder::Block::detach(RenderBlockFlow& parent, RenderObject& child, RenderTreeBuilder::WillBeDestroyed willBeDestroyed, CanCollapseAnonymousBlock canCollapseAnonymousBlock)
{
    if (!parent.renderTreeBeingDestroyed()) {
        auto* fragmentedFlow = parent.multiColumnFlow();
        if (fragmentedFlow && fragmentedFlow != &child)
            m_builder.multiColumnBuilder().multiColumnRelativeWillBeRemoved(*fragmentedFlow, child, canCollapseAnonymousBlock);
    }
    return detach(static_cast<RenderBlock&>(parent), child, willBeDestroyed, canCollapseAnonymousBlock);
}

RenderPtr<RenderBlockFlow> RenderTreeBuilder::Block::createAnonymousBlockWithStyle(Document& document, const Style::ComputedStyle& style)
{
    RenderPtr<RenderBlockFlow> newBox = createRenderer<RenderBlockFlow>(RenderObject::Type::BlockFlow, document, Style::ComputedStyle::createAnonymousStyleWithDisplay(style, Style::DisplayType::BlockFlow));
    newBox->initializeStyle();
    return newBox;
}

}
