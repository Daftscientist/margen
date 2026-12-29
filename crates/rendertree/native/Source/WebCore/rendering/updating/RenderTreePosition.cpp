/*
 * Copyright (C) 2015 Apple Inc. All rights reserved.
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
#include "RenderTreePosition.h"

#include "AXNotificationSink.h"
#include "ComposedTreeIterator.h"
#include "ContainerNodeInlines.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "PseudoElement.h"
#include "RenderBlockFlow.h"
#include "RenderElementInlines.h"
#include "RenderInline.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderTreeBuilder.h"
#include "RenderTreeTeardown.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "Text.h"

namespace WebCore {

void RenderTreePosition::computeNextSibling(const Node& node)
{
    ASSERT(!node.renderer());
    if (m_hasValidNextSibling) {
#if ASSERT_ENABLED
        const unsigned oNSquaredAvoidanceLimit = 20;
        bool skipAssert = m_parent->isRenderView() || ++m_assertionLimitCounter > oNSquaredAvoidanceLimit;
        ASSERT(skipAssert || nextSiblingRenderer(node) == m_nextSibling);
#endif
        return;
    }
    m_nextSibling = nextSiblingRenderer(node);
    m_hasValidNextSibling = true;
}

void RenderTreePosition::invalidateNextSibling(const RenderObject& siblingRenderer)
{
    if (!m_hasValidNextSibling)
        return;
    if (m_nextSibling == &siblingRenderer)
        m_hasValidNextSibling = false;
}

RenderObject* RenderTreePosition::nextSiblingRenderer(const Node& node) const
{
    ASSERT(!node.renderer());

    RefPtr parentElement = m_parent->element();
    if (!parentElement)
        return nullptr;
    // FIXME: PlugingReplacement shadow trees are very wrong.
    if (parentElement == &node)
        return nullptr;

    Vector<Element*, 30> elementStack;

    // In the common case ancestor == parentElement immediately and this just pushes parentElement into stack.
    RefPtr ancestor = node.parentElementInComposedTree();
    while (true) {
        elementStack.append(ancestor.get());
        if (ancestor == parentElement)
            break;
        ancestor = ancestor->parentElementInComposedTree();
        ASSERT(ancestor);
    }
    elementStack.reverse();

    auto composedDescendants = composedTreeDescendants(*parentElement);

    auto initializeIteratorConsideringPseudoElements = [&] {
        if (auto* pseudoElement = dynamicDowncast<PseudoElement>(node)) {
            RefPtr host = pseudoElement->hostElement();
            if (node.isBeforePseudoElement()) {
                if (host != parentElement)
                    return composedDescendants.at(*host).traverseNext();
                return composedDescendants.begin();
            }
            ASSERT(node.isAfterPseudoElement());
            elementStack.removeLast();
            if (host != parentElement)
                return composedDescendants.at(*host).traverseNextSkippingChildren();
            return composedDescendants.end();
        }
        return composedDescendants.at(node).traverseNextSkippingChildren();
    };

    auto pushCheckingForAfterPseudoElementRenderer = [&] (Element& element) -> RenderElement* {
        ASSERT(!element.isPseudoElement());
        if (auto* before = element.beforePseudoElement()) {
            if (auto* renderer = before->renderer())
                return renderer;
        }
        elementStack.append(&element);
        return nullptr;
    };

    // Leaves the elements around the last node, up to the parent of the next one. An iterator that starts at a node inside several
    // elements does not know the depth of what follows them.
    auto popCheckingForAfterPseudoElementRenderers = [&] (const Element* nextParent) -> RenderElement* {
        while (!elementStack.isEmpty() && elementStack.last() != nextParent) {
            RefPtr element = elementStack.takeLast();
            // In the render tree, the order should be the following:
            // <element>
            // ├─ element contents
            // ├─ ::after
            // └─ ::picker-icon
            if (auto* after = element->afterPseudoElement()) {
                if (auto* renderer = after->renderer())
                    return renderer;
            }
            // "::picker-icon generates a box as if it was an child of its originating element, after
            // any boxes generated by the ::after pseudo-element, with content as specified
            // by content."
            // https://drafts.csswg.org/css-forms-1/#picker-icon
            if (CheckedPtr renderer = element->renderer()) {
                if (auto* pickerIconRenderer = renderer->pseudoElementRenderer(PseudoElementType::PickerIcon).get())
                    return pickerIconRenderer;
            }
        }
        return nullptr;
    };

    auto it = initializeIteratorConsideringPseudoElements();
    auto end = composedDescendants.end();

    while (it != end) {
        if (auto* renderer = popCheckingForAfterPseudoElementRenderers(it->parentElementInComposedTree()))
            return renderer;

        if (auto* renderer = it->renderer())
            return renderer;

        if (RefPtr element = dynamicDowncast<Element>(*it)) {
            if (element->hasDisplayContents()) {
                if (auto* renderer = pushCheckingForAfterPseudoElementRenderer(*element))
                    return renderer;
                it.traverseNext();
                continue;
            }
        }

        it.traverseNextSkippingChildren();
    }

    return popCheckingForAfterPseudoElementRenderers(nullptr);
}

RenderElement* RenderTreeWhiteSpace::renderingParent(const Node& node)
{
    for (RefPtr ancestor = node.parentElementInComposedTree(); ancestor; ancestor = ancestor->parentElementInComposedTree()) {
        if (auto* renderer = ancestor->renderer())
            return renderer;
        if (!ancestor->hasDisplayContents())
            return nullptr;
    }
    return nullptr;
}

// The parent a renderer had when its siblings were made. A box that spans columns (column-span: all) moves out of it once the
// columns are built, and leaves a placeholder.
static const RenderElement* parentInContentOrder(const RenderObject& renderer)
{
    auto* parent = renderer.parent();
    auto* container = dynamicDowncast<RenderBlockFlow>(parent);
    auto* box = dynamicDowncast<RenderBox>(renderer);
    if (!container || !container->multiColumnFlow() || !box)
        return parent;
    auto* placeholder = container->multiColumnFlow()->findColumnSpannerPlaceholder(*box);
    return placeholder ? placeholder->parent() : parent;
}

static bool wouldBeFirstInlineContentOfBlock(const RenderElement& parent, const RenderObject* previous)
{
    if (!parent.isRenderBlock())
        return false;
    if (!previous)
        return !parent.childrenInline();
    auto* previousParent = parentInContentOrder(*previous);
    if (previousParent == &parent) {
        if (!parent.childrenInline())
            return !previous->isInline();
        if (parent.isAnonymous())
            return false;
        return !previous->isInline() && !previous->isOutOfFlowPositioned() && !previous->isFloating();
    }
    if (previousParent && previousParent->isAnonymous())
        return !previousParent->childrenInline() && !previous->isInline();
    return false;
}

bool RenderTreeWhiteSpace::textRendererIsNeeded(const RenderElement& parent, const Text& text, const RenderObject* previous, bool followsInFlowContent)
{
    if (!parent.canHaveChildren())
        return false;
    if (RefPtr parentElement = parent.element(); parentElement && !parentElement->childShouldCreateRenderer(text))
        return false;
    if (text.isEditingText())
        return true;
    if (!text.length())
        return false;
    if (!text.containsOnlyASCIIWhitespace())
        return true;
    if (is<RenderText>(previous))
        return true;
    if (parent.isRenderTable() || parent.isRenderTableRow() || parent.isRenderTableSection() || parent.isRenderTableCol()
        || parent.isRenderFrameSet() || parent.isRenderGrid() || (parent.isRenderFlexibleBox() && !parent.isRenderButton()))
        return false;
    if (parent.style().preserveNewline())
        return true;
    if (previous && previous->isBR())
        return false;
    if (parent.isRenderInline())
        return !previous || previous->isInline() || previous->isOutOfFlowPositioned();
    if (wouldBeFirstInlineContentOfBlock(parent, previous))
        return false;
    return followsInFlowContent;
}

namespace {

// The renderers before a place among the children of a rendering parent, in the order of the composed tree.
struct PrecedingContent {
    const RenderObject* last { nullptr };
    bool hasInFlowContent { false };

    void append(const Node& node)
    {
        auto* renderer = node.renderer();
        if (!renderer)
            return;
        last = renderer;
        hasInFlowContent |= renderer->isInFlow();
    }

    void prepend(const PrecedingContent& before)
    {
        if (!last)
            last = before.last;
        hasInFlowContent |= before.hasInFlowContent;
    }

    bool isComplete() const { return last && hasInFlowContent; }
};

}

static PrecedingContent contentOf(const Node& node)
{
    PrecedingContent content;
    if (node.renderer()) {
        content.append(node);
        return content;
    }
    RefPtr element = dynamicDowncast<Element>(node);
    if (!element || !element->hasDisplayContents())
        return content;
    if (auto* before = element->beforePseudoElement())
        content.append(*before);
    for (auto& child : composedTreeChildren(const_cast<Element&>(*element))) {
        auto childContent = contentOf(child);
        childContent.prepend(content);
        content = childContent;
    }
    return content;
}

static PrecedingContent contentBefore(const Node& node)
{
    PrecedingContent content;
    RefPtr current = &node;
    while (RefPtr parent = current->parentElementInComposedTree()) {
        auto siblings = composedTreeChildren(const_cast<Element&>(*parent));
        auto end = siblings.end();
        for (auto it = --siblings.at(*current); it != end; --it) {
            content.prepend(contentOf(*it));
            if (content.isComplete())
                return content;
        }
        if (auto* before = parent->beforePseudoElement()) {
            PrecedingContent beforeContent;
            beforeContent.append(*before);
            content.prepend(beforeContent);
        }
        if (parent->renderer() || !parent->hasDisplayContents())
            break;
        current = WTF::move(parent);
    }
    return content;
}

static void createWhiteSpaceRenderer(Text& text, RenderElement& parent, RenderTreeBuilder& builder)
{
    RenderTreePosition position(parent);
    position.computeNextSibling(text);
    auto renderer = text.createTextRenderer(parent.style());
    if (!parent.isChildAllowed(*renderer, parent.style()))
        return;
    text.setRenderer(renderer.get());

    // Text of a display: contents element whose inherited style differs from the parent box's has an inline box with that style.
    RefPtr parentElement = text.parentElementInComposedTree();
    auto* contentsStyle = parentElement && !parentElement->renderer() ? parentElement->existingComputedStyle() : nullptr;
    if (contentsStyle && !parent.style().inheritedEqual(*contentsStyle)) {
        auto wrapperStyle = Style::ComputedStyle::create();
        wrapperStyle.inheritFrom(*contentsStyle);
        auto wrapper = createRenderer<RenderInline>(RenderObject::Type::Inline, text.document(), WTF::move(wrapperStyle));
        wrapper->initializeStyle();
        auto& attachedWrapper = *wrapper;
        builder.attach(parent, WTF::move(wrapper), position.nextSibling());
        renderer->setInlineWrapperForDisplayContents(&attachedWrapper);
        builder.attach(attachedWrapper, WTF::move(renderer));
    } else
        builder.attach(parent, WTF::move(renderer), position.nextSibling());

    if (CheckedPtr sink = text.document().axSink())
        sink->onRendererCreated(text);
}

void RenderTreeWhiteSpace::updateAfter(Node& node, RenderTreeBuilder& builder)
{
    CheckedPtr parent = renderingParent(node);
    if (!parent || !parent->element() || parent->renderTreeBeingDestroyed() || RenderTreeBuilder::isRebuildRootForChildren(*parent))
        return;
    // Nothing is laid out after ::after. When the content of a slot changes, the whole tree of the shadow host is made again.
    if (node.isAfterPseudoElement() || (node.parentElement() && node.parentElement()->shadowRoot()))
        return;

    // Only white space needs a look. What follows it is as before, once a renderer that takes part in the flow is reached.
    Vector<Ref<Text>, 4> whiteSpace;
    RefPtr parentElement = parent->element();
    auto descendants = composedTreeDescendants(*parentElement);
    auto start = [&] {
        auto* pseudoElement = dynamicDowncast<PseudoElement>(node);
        if (!pseudoElement)
            return descendants.at(node).traverseNextSkippingChildren();
        RefPtr host = pseudoElement->hostElement();
        return host == parentElement ? descendants.begin() : descendants.at(*host).traverseNext();
    };
    for (auto it = start(), end = descendants.end(); it != end;) {
        if (RefPtr text = dynamicDowncast<Text>(*it)) {
            if (!text->containsOnlyASCIIWhitespace())
                break;
            // The next style update gives text that was just inserted its renderer.
            if (!text->hasInvalidRenderer())
                whiteSpace.append(text.releaseNonNull());
            it.traverseNextSkippingChildren();
            continue;
        }
        Ref element = downcast<Element>(*it);
        if (auto* renderer = element->renderer()) {
            if (renderer->isInFlow())
                break;
        } else if (element->hasDisplayContents()) {
            if (auto* before = element->beforePseudoElement(); before && before->renderer() && before->renderer()->isInFlow())
                break;
            it.traverseNext();
            continue;
        }
        it.traverseNextSkippingChildren();
    }

    for (auto& text : whiteSpace) {
        auto preceding = contentBefore(text);
        bool isNeeded = textRendererIsNeeded(*parent, text, preceding.last, preceding.hasInFlowContent);
        if (isNeeded == !!text->renderer()) {
            // Text after a renderer that stays needs one as before.
            if (isNeeded)
                return;
            continue;
        }
        if (isNeeded)
            createWhiteSpaceRenderer(text, *parent, builder);
        else
            RenderTreeTeardown::tearDownTextRenderer(text, nullptr, builder);
    }
}

}
