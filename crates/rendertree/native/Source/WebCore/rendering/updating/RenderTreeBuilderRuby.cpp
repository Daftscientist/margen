/*
 * Copyright (C) 20170-2024 Apple Inc. All rights reserved.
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
#include "RenderTreeBuilderRuby.h"

#include "RenderBlock.h"
#include "RenderBlockFlow.h"
#include "RenderInline.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "RenderTreeBuilder.h"
#include "RenderTreeBuilderBlock.h"
#include "RenderTreeBuilderInline.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "UnicodeBidi.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTreeBuilder::Ruby);

RenderTreeBuilder::Ruby::Ruby(RenderTreeBuilder& builder)
    : m_builder(builder)
{
}

Style::ComputedStyle createAnonymousStyleForRuby(const Style::ComputedStyle& parentStyle, Style::Display display)
{
    ASSERT(display == Style::DisplayType::InlineRuby || display == Style::DisplayType::RubyBase);

    auto style = Style::ComputedStyle::createAnonymousStyleWithDisplay(parentStyle, display);
    style.setUnicodeBidi(UnicodeBidi::Isolate);
    if (display == Style::DisplayType::RubyBase)
        style.setTextWrapMode(TextWrapMode::NoWrap);
    return style;
}

static RenderPtr<RenderElement> createAnonymousRendererForRuby(RenderElement& parent, Style::Display display)
{
    auto style = createAnonymousStyleForRuby(parent.style(), display);
    auto ruby = createRenderer<RenderInline>(RenderObject::Type::Inline, protect(parent.document()), WTF::move(style));
    ruby->initializeStyle();
    return ruby;
}

static bool isAnonymousBase(const RenderObject& renderer)
{
    return renderer.isAnonymous() && is<RenderInline>(renderer) && renderer.style().display() == Style::DisplayType::RubyBase;
}

static bool isAnonymousRuby(const RenderObject& renderer)
{
    return renderer.isAnonymous() && is<RenderInline>(renderer) && renderer.style().display() == Style::DisplayType::InlineRuby;
}

// Where the children of a block are: in its columns, if it has some.
static RenderElement& contentContainer(RenderElement& parent)
{
    auto* blockFlow = dynamicDowncast<RenderBlockFlow>(parent);
    return blockFlow && blockFlow->multiColumnFlow() ? *blockFlow->multiColumnFlow() : parent;
}

// The child of `parent` that is `renderer` or has it inside.
static RenderObject* childAround(RenderElement& parent, RenderObject* renderer)
{
    auto& container = contentContainer(parent);
    if (renderer == &container)
        return container.firstChild();
    while (renderer && renderer->parent() != &container)
        renderer = renderer->parent();
    return renderer;
}

static bool isRubyText(const RenderObject* renderer)
{
    auto* element = dynamicDowncast<RenderElement>(renderer);
    return element && element->style().display() == Style::DisplayType::RubyText;
}

bool RenderTreeBuilder::Ruby::isBaseOfRubyText(const RenderObject& renderer)
{
    return isAnonymousBase(renderer) && isRubyText(renderer.nextSibling());
}

// Two anonymous ruby boxes meet when the ruby between them leaves.
void RenderTreeBuilder::Ruby::joinAnonymousRubiesAround(RenderObject& renderer)
{
    auto* ruby = &renderer;
    if (ruby->parent() && isAnonymousRuby(*ruby->parent()))
        ruby = ruby->parent();
    if (!isAnonymousRuby(*ruby))
        return;
    auto join = [&](RenderObject* first, RenderObject* second) {
        if (!first || !second || !isAnonymousRuby(*first) || !isAnonymousRuby(*second))
            return;
        m_builder.moveAllChildren(downcast<RenderInline>(*second), downcast<RenderInline>(*first), NormalizeAfterInsertion::No);
        m_builder.destroy(*second, CanCollapseAnonymousBlock::No);
    };
    join(ruby, ruby->nextSibling());
    // The caller still uses the renderer it gave.
    if (ruby != &renderer)
        join(ruby->previousSibling(), ruby);
}

// In a new tree, where every child is attached after the last one, inline content goes into the base before it, and ruby text
// without a base before it gets an empty one.
void RenderTreeBuilder::Ruby::normalizeBasesAround(RenderObject& renderer)
{
    auto* child = &renderer;
    if (child->parent() && isAnonymousBase(*child->parent()))
        child = child->parent();
    joinAnonymousRubiesAround(*child);
    CheckedPtr ruby = dynamicDowncast<RenderInline>(isAnonymousRuby(*child) ? child : child->parent());
    if (!ruby || !isContainer(*ruby))
        return;

    for (child = ruby->firstChild(); child;) {
        SingleThreadWeakPtr next = child->nextSibling();
        CheckedPtr previousBase = dynamicDowncast<RenderInline>(child->previousSibling());
        if (previousBase && previousBase->style().display() != Style::DisplayType::RubyBase)
            previousBase = nullptr;
        if (isRubyText(child) && !previousBase)
            m_builder.attachToRenderElementInternal(*ruby, createAnonymousRendererForRuby(*ruby, Style::DisplayType::RubyBase), child);
        else if (isAnonymousBase(*child)) {
            auto& base = downcast<RenderInline>(*child);
            if (previousBase)
                m_builder.moveAllChildren(base, *previousBase, NormalizeAfterInsertion::No);
            if (previousBase || (!base.firstChild() && !isRubyText(next.get())))
                m_builder.destroy(base, CanCollapseAnonymousBlock::No);
        }
        child = next.get();
    }
}

bool RenderTreeBuilder::Ruby::isContainer(const RenderElement& renderer)
{
    auto display = renderer.style().display();
    if (display == Style::DisplayType::InlineRuby)
        return is<RenderInline>(renderer) && !renderer.isRenderSVGInline();
    return display == Style::DisplayType::BlockRuby && renderer.type() == RenderObject::Type::BlockFlow && !renderer.isFieldset();
}

// "display: ruby-base" can also be on a box that is not an inline box, such as an <svg>. That one goes into an anonymous base.
static bool isRubyBase(const RenderObject& renderer)
{
    return is<RenderInline>(renderer) && renderer.style().display() == Style::DisplayType::RubyBase;
}

CheckedRef<RenderElement> RenderTreeBuilder::Ruby::findOrCreateParentForStyleBasedRubyChild(RenderElement& parent, const RenderObject& child, RenderObject*& beforeChild)
{
    CheckedRef<RenderElement> beforeChildAncestor = parent;

    CheckedPtr childElement = dynamicDowncast<RenderElement>(child);
    if (childElement && childElement->style().display() == Style::DisplayType::InlineRuby && isContainer(*childElement) && beforeChildAncestor->style().display() == Style::DisplayType::BlockRuby)
        return beforeChildAncestor;

    if (beforeChildAncestor->style().display() == Style::DisplayType::BlockRuby) {
        // Content goes into the anonymous ruby box beside it. <ruby blockified><ruby> is valid, and such a ruby stands beside the
        // anonymous ones, so there can be several of them.
        if (auto* rubyAround = childAround(beforeChildAncestor, beforeChild); rubyAround && isAnonymousRuby(*rubyAround)) {
            if (beforeChild == rubyAround)
                beforeChild = downcast<RenderElement>(*rubyAround).firstChild();
            return downcast<RenderElement>(*rubyAround);
        } else if (rubyAround)
            beforeChild = rubyAround;
        auto* previous = beforeChild ? beforeChild->previousSibling() : contentContainer(beforeChildAncestor).lastChild();
        if (previous && isAnonymousRuby(*previous)) {
            beforeChild = nullptr;
            return downcast<RenderElement>(*previous);
        }
    }

    if (beforeChildAncestor->style().display() != Style::DisplayType::InlineRuby) {
        auto rubyContainer = createAnonymousRendererForRuby(beforeChildAncestor, Style::DisplayType::InlineRuby);
        WeakPtr newParent = rubyContainer.get();
        m_builder.attach(parent, WTF::move(rubyContainer), beforeChild);
        beforeChild = nullptr;
        return *newParent;
    }

    if (isRubyBase(child) || (childElement && childElement->style().display() == Style::DisplayType::RubyText))
        return beforeChildAncestor;

    if (beforeChild && isRubyBase(*beforeChild->parent()))
        return *beforeChild->parent();

    auto* previous = beforeChild ? beforeChild->previousSibling() : beforeChildAncestor->lastChild();
    if (previous && isRubyBase(*previous)) {
        beforeChild = nullptr;
        return downcast<RenderElement>(*previous);
    }

    auto rubyBase = createAnonymousRendererForRuby(beforeChildAncestor, Style::DisplayType::RubyBase);
    rubyBase->initializeStyle();
    WeakPtr newParent = rubyBase.get();
    m_builder.inlineBuilder().attach(downcast<RenderInline>(parent), WTF::move(rubyBase), beforeChild);
    beforeChild = nullptr;
    return *newParent;
}

// Moves `beforeChild` and what follows it into an anonymous box of its own, unless the box begins with it. Returns the box that
// begins with it.
RenderObject* RenderTreeBuilder::Ruby::splitBefore(RenderInline& box, RenderObject& beforeChild, Style::Display display)
{
    ASSERT(beforeChild.parent() == &box);
    if (!beforeChild.previousSibling())
        return &box;
    auto newBox = createAnonymousRendererForRuby(*box.parent(), display);
    CheckedRef secondBox = downcast<RenderInline>(*newBox);
    m_builder.attachToRenderElementInternal(*box.parent(), WTF::move(newBox), box.nextSibling());
    m_builder.moveChildren(box, secondBox, &beforeChild, nullptr, NormalizeAfterInsertion::No);
    return secondBox.ptr();
}

RenderObject* RenderTreeBuilder::Ruby::splitAnonymousRuby(RenderInline& ruby, RenderObject& beforeChild)
{
    CheckedPtr child = &beforeChild;
    while (child->parent() != &ruby) {
        CheckedPtr base = dynamicDowncast<RenderInline>(child->parent());
        child = base && base->parent() == &ruby && isAnonymousBase(*base) ? splitBefore(*base, *child, Style::DisplayType::RubyBase) : child->parent();
    }
    return splitBefore(ruby, *child, Style::DisplayType::InlineRuby);
}

void RenderTreeBuilder::Ruby::attachForStyleBasedRuby(RenderElement& parent, RenderPtr<RenderObject> child, RenderObject* beforeChild)
{
    if (parent.style().display() == Style::DisplayType::BlockRuby) {
        ASSERT(child->style().display() == Style::DisplayType::InlineRuby);
        if (auto* rubyAround = childAround(parent, beforeChild); rubyAround && rubyAround != beforeChild && isAnonymousRuby(*rubyAround))
            beforeChild = splitAnonymousRuby(downcast<RenderInline>(*rubyAround), *beforeChild);
        m_builder.attachToRenderElementInternal(contentContainer(parent), WTF::move(child), beforeChild);
        return;
    }
    ASSERT(parent.style().display() == Style::DisplayType::InlineRuby);
    ASSERT(child->style().display() == Style::DisplayType::RubyBase || child->style().display() == Style::DisplayType::RubyText);

    while (beforeChild && beforeChild->parent() && beforeChild->parent() != &parent) {
        // In the middle of an anonymous base: what follows gets a base of its own.
        CheckedPtr base = dynamicDowncast<RenderInline>(beforeChild->parent());
        if (base && base->parent() == &parent && isAnonymousBase(*base)) {
            beforeChild = splitBefore(*base, *beforeChild, Style::DisplayType::RubyBase);
            break;
        }
        beforeChild = beforeChild->parent();
    }

    if (child->style().display() == Style::DisplayType::RubyText) {
        // Create an empty anonymous base if it is missing.
        WeakPtr previous = beforeChild ? beforeChild->previousSibling() : parent.lastChild();
        if (!previous || !isRubyBase(*previous)) {
            auto rubyBase = createAnonymousRendererForRuby(parent, Style::DisplayType::RubyBase);
            m_builder.attachToRenderElementInternal(parent, WTF::move(rubyBase), beforeChild);
        }
    }
    m_builder.attachToRenderElementInternal(parent, WTF::move(child), beforeChild);
}

}
