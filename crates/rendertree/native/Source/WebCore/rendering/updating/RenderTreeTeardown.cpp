/*
 * Copyright (C) 2016-2021 Apple Inc. All rights reserved.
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
#include "RenderTreeTeardown.h"

#include "ComposedTreeAncestorIterator.h"
#include "ComposedTreeIterator.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "Element.h"
#include "HTMLSlotElement.h"
#include "NodeRendererInlines.h"
#include "PseudoElement.h"
#include "RenderBoxInlines.h"
#include "RenderCounter.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerModelObject.h"
#include "RenderListItem.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSet.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderTreeBuilder.h"
#include "RenderTreeBuilderGeneratedContent.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "Styleable.h"
#include "StyleableInlines.h"
#include "StyleableRenderAdapter.h"
#include "Text.h"

namespace WebCore {

// Moved from the style composer (stylecompose/RenderTreeUpdater.cpp): destroying renderers is render-tree work that
// the DOM asks for directly (through the render layer, RenderDOMServices), so it must not need the composer. The bodies
// are unchanged except that cancelling style-originated animations goes through the canceller the composer installs
// (see setStyleOriginatedAnimationCanceller) instead of calling the composer's animation coordinator.

static RenderTreeTeardown::StyleOriginatedAnimationCanceller styleOriginatedAnimationCanceller;

void RenderTreeTeardown::setStyleOriginatedAnimationCanceller(StyleOriginatedAnimationCanceller canceller)
{
    ASSERT(!styleOriginatedAnimationCanceller || styleOriginatedAnimationCanceller == canceller);
    styleOriginatedAnimationCanceller = canceller;
}

static void cancelStyleOriginatedAnimations(const Styleable& styleable)
{
    if (styleOriginatedAnimationCanceller)
        styleOriginatedAnimationCanceller(styleable);
}

// The same walk as the style composer's (RenderTreeUpdater.cpp): the nearest composed-tree ancestor with a renderer,
// hopping through display: contents.
static RefPtr<Element> NODELETE findRenderingAncestor(Node& node)
{
    for (SUPPRESS_UNCOUNTED_LOCAL auto& ancestor : composedTreeAncestors(node)) {
        if (ancestor.renderer())
            return ancestor;
        if (!ancestor.hasDisplayContents())
            return nullptr;
    }
    return nullptr;
}

static void invalidateRebuildRootIfNeeded(Node& node)
{
    RefPtr ancestor = findRenderingAncestor(node);
    if (!ancestor)
        return;
    if (!RenderTreeBuilder::isRebuildRootForChildren(*ancestor->renderer()))
        return;
    ancestor->invalidateRenderer();
}

// The node's renderer is gone: a list marker or first letter of a block around it may have been in it.
static void updateMarkersAndFirstLettersAround(Node& node, RenderTreeBuilder& builder)
{
    RefPtr ancestor = findRenderingAncestor(node);
    if (!ancestor || ancestor->renderer()->renderTreeBeingDestroyed())
        return;
    builder.updateMarkersAndFirstLettersAround(*ancestor->renderer());
}

// What the renderer counted is gone, so the counters after it have other numbers, and the quotes other marks. No element gets a
// new style for that, so no style update would find out.
static void updateQuotesAndCounters(RenderView& view, RenderTreeBuilder& builder)
{
    if (view.renderTreeBeingDestroyed())
        return;
    RenderTreeBuilderGeneratedContent::updateQuotes(view, builder);
    RenderCounter::updateCountersNeedingUpdate(view);
}

void RenderTreeTeardown::tearDownRenderers(Element& root, TeardownType teardownType)
{
    if (!root.renderer() && !root.hasDisplayContents())
        return;
    auto* view = renderViewOf(root.document());
    if (!view)
        return;

    RenderTreeBuilder builder(*view);
    tearDownRenderers(root, teardownType, builder);
    RenderTreeWhiteSpace::updateAfter(root, builder);
    updateMarkersAndFirstLettersAround(root, builder);
    updateQuotesAndCounters(*view, builder);
    invalidateRebuildRootIfNeeded(root);
}

void RenderTreeTeardown::tearDownRenderers(Element& root)
{
    tearDownRenderers(root, TeardownType::Full);
}

void RenderTreeTeardown::tearDownRenderersForShadowRootInsertion(Element& host)
{
    ASSERT(!host.shadowRoot());
    tearDownRenderers(host, TeardownType::FullAfterShadowRootInsertion);
}

void RenderTreeTeardown::tearDownRenderersAfterSlotChange(Element& host)
{
    ASSERT(host.shadowRoot());
    auto* view = renderViewOf(host.document());
    if (!view)
        return;

    if (!host.renderer() && !host.hasDisplayContents())
        return;

    // Margen: nothing below the host is rendered, as after an earlier change of its slots that was not followed by an update.
    // Without this, adding the options of a <select> one by one walks all options for each of them. Elements in the top layer
    // have their renderers elsewhere.
    if (host.renderer() && !host.renderer()->firstChild() && !host.document().hasTopLayerElement())
        return;

    RenderTreeBuilder builder(*view);

    tearDownDescendantRenderers(host, TeardownType::RendererUpdate, builder);

    // Remove any remaining child renderers (pseudo-elements like ::picker-icon,
    // ::before, ::after, anonymous blocks, etc.) so they get recreated at the
    // correct position when the tree is rebuilt.
    if (auto* hostRenderer = host.renderer()) {
        while (auto* child = hostRenderer->firstChild())
            builder.destroy(*child);
    }
}

void RenderTreeTeardown::tearDownRenderer(Text& text)
{
    auto* view = renderViewOf(text.document());
    if (!view)
        return;

    RenderTreeBuilder builder(*view);
    tearDownTextRenderer(text, { }, builder);
    RenderTreeWhiteSpace::updateAfter(text, builder);
    updateMarkersAndFirstLettersAround(text, builder);
    invalidateRebuildRootIfNeeded(text);
}

enum class DidRepaintAndMarkContainingBlock : bool { No, Yes };
static std::optional<DidRepaintAndMarkContainingBlock> repaintAndMarkContainingBlockDirtyBeforeTearDown(const Element& root, auto composedTreeDescendantsIterator)
{
    auto* destroyRootRenderer = root.renderer();
    if (destroyRootRenderer && destroyRootRenderer->renderTreeBeingDestroyed())
        return { };

    auto markContainingBlockDirty = [&](auto& renderer) {
        auto* container = renderer.container();
        if (!container) {
            ASSERT_NOT_REACHED();
            renderer.setNeedsLayout();
            return;
        }
        if (!renderer.isOutOfFlowPositioned()) {
            container->setChildNeedsLayout();
            container->invalidateContentLogicalWidths();
            return;
        }
        container->setNeedsLayoutForOverflowChange();
    };

    auto repaintBackdropIfApplicable = [&](auto& renderer) {
        if (auto backdropRenderer = renderer.pseudoElementRenderer(PseudoElementType::Backdrop))
            backdropRenderer->repaint(RenderObject::ForceRepaint::Yes);
    };

    auto repaintRoot = [&](auto& destroyRoot) {
        if (destroyRoot.isBody()) {
            destroyRoot.view().repaintRootContents();
            return;
        }
        auto shouldForceRepaint = [&] {
            CheckedPtr destroyRootWithLayer = dynamicDowncast<RenderLayerModelObject>(destroyRoot);
            if (!destroyRootWithLayer || !destroyRootWithLayer->hasLayer())
                return false;

            // When any subtree repaint is propagated to this destroy root layer, we have to force it here
            // as this layer will not be around to issue it _after_ layout.
            // We also need to force repaint on a non-inflow box as the parent layer with full-repaint status would not
            // necessarily enclose this box.
            return destroyRootWithLayer->layer()->needsFullRepaint() || destroyRootWithLayer->isOutOfFlowPositioned();
        };
        destroyRoot.repaint(shouldForceRepaint() ? RenderObject::ForceRepaint::Yes : RenderObject::ForceRepaint::No);
    };

    if (destroyRootRenderer) {
        repaintRoot(*destroyRootRenderer);
        repaintBackdropIfApplicable(*destroyRootRenderer);
        markContainingBlockDirty(*destroyRootRenderer);
    }

    for (auto it = composedTreeDescendantsIterator.begin(), end = composedTreeDescendantsIterator.end(); it != end; ++it) {
        auto* renderer = it->renderer();
        if (!renderer)
            continue;

        // If child is the start or end of the selection, then clear the selection to
        // avoid problems of invalid pointers.
        if (renderer->isSelectionBorder())
            renderer->editing().setNeedsSelectionUpdate(RevealSelectionAfterUpdate::NotForced);

        auto* renderElement = dynamicDowncast<RenderElement>(renderer);
        if (!renderElement)
            continue;

        auto shouldRepaint = [&] {
            if (!renderElement->everHadLayout())
                return false;
            if (renderElement->style().opacity().isTransparent())
                return false;
            if (renderElement->isOutOfFlowPositioned())
                return destroyRootRenderer != renderElement->containingBlock() || !destroyRootRenderer->hasNonVisibleOverflow();
            if (renderElement->isFloating() || renderElement->isPositioned())
                return !destroyRootRenderer || !destroyRootRenderer->hasNonVisibleOverflow();
            return false;
        };
        if (shouldRepaint())
            renderElement->repaint();
        repaintBackdropIfApplicable(*renderElement);
        if (renderElement->isOutOfFlowPositioned()) {
            // FIXME: Ideally we would check if containing block is the destory root or a descendent of the destroy root.
            markContainingBlockDirty(*renderElement);
        }
    }
    return destroyRootRenderer ? DidRepaintAndMarkContainingBlock::Yes : DidRepaintAndMarkContainingBlock::No;
}

template<RenderTreeTeardown::TeardownScope scope>
void RenderTreeTeardown::tearDownRenderersInternal(Element& root, TeardownType teardownType, RenderTreeBuilder& builder)
{
    Vector<Element*, 30> teardownStack;

    auto push = [&](Element& element) {
        if constexpr (scope == TeardownScope::DescendantsOnly) {
            if (&element == &root) {
                teardownStack.append(&element);
                return;
            }
        }
        if (element.hasCustomStyleResolveCallbacks())
            element.willDetachRenderers();
        teardownStack.append(&element);
    };

    auto pop = [&](unsigned depth, NeedsRepaintAndLayout needsRepaintAndLayout) {
        while (teardownStack.size() > depth) {
            Ref element = *teardownStack.takeLast();

            if constexpr (scope == TeardownScope::DescendantsOnly) {
                if (element.ptr() == &root)
                    continue;
            }

            auto styleable = Styleable::fromElement(element.get());

            // Make sure we don't leave any renderers behind in nodes outside the composed tree.
            // See ComposedTreeIterator::ComposedTreeIterator().
            if (is<HTMLSlotElement>(element.get()) || element->shadowRoot())
                tearDownLeftoverChildrenOfComposedTree(element.get(), builder);

            switch (teardownType) {
            case TeardownType::FullAfterShadowRootInsertion:
                if (element.ptr() == &root) {
                    // Keep animations going on the host.
                    StyleableRenderAdapter::willChangeRenderer(styleable);
                    break;
                }
                element->clearHoverAndActiveStatusBeforeDetachingRenderer();
                break;
            case TeardownType::Full:
                cancelStyleOriginatedAnimations(styleable);
                element->clearHoverAndActiveStatusBeforeDetachingRenderer();
                break;
            case TeardownType::RendererUpdateCancelingAnimations:
                cancelStyleOriginatedAnimations(styleable);
                break;
            case TeardownType::RendererUpdate:
                StyleableRenderAdapter::willChangeRenderer(styleable);
                break;
            }

            tearDownBeforePseudoElement(element.get(), builder, WhiteSpaceAfterIt::IsTornDown);
            removeAfterPseudoElement(element.get(), builder);

            if (!is<PseudoElement>(element.get())) {
                // ::before and ::after cannot have a ::marker pseudo-element addressable via
                // CSS selectors, and as such cannot possibly have animations on them. Additionally,
                // we cannot create a Styleable with a PseudoElement.
                if (auto* renderListItem = dynamicDowncast<RenderListItem>(element->renderer())) {
                    if (renderListItem->markerRenderer())
                        cancelStyleOriginatedAnimations(Styleable(element.get(), Style::PseudoElementIdentifier { PseudoElementType::Marker }));
                }
            }

            if (auto* renderer = element->renderer()) {
                if (needsRepaintAndLayout == NeedsRepaintAndLayout::Yes) {
                    renderer->repaint();
                    if (auto* parent = renderer->parent()) {
                        parent->setChildNeedsLayout();
                        parent->invalidateContentLogicalWidths();
                    }
                }
                if (auto backdropRenderer = renderer->pseudoElementRenderer(PseudoElementType::Backdrop))
                    builder.destroyAndCleanUpAnonymousWrappers(*backdropRenderer, { });
                builder.destroyAndCleanUpAnonymousWrappers(*renderer, root.renderer());
                element->setRenderer(nullptr);
            }

            if (element->hasCustomStyleResolveCallbacks())
                element->didDetachRenderers();
        }
    };

    push(root);

    auto descendants = composedTreeDescendants(root);
    auto didRepaintRoot = repaintAndMarkContainingBlockDirtyBeforeTearDown(root, descendants);
    auto needsDescendantRepaintAndLayout = !didRepaintRoot || *didRepaintRoot == DidRepaintAndMarkContainingBlock::Yes ? NeedsRepaintAndLayout::No : NeedsRepaintAndLayout::Yes;
    for (auto it = descendants.begin(), end = descendants.end(); it != end; ++it) {
        pop(it.depth(), needsDescendantRepaintAndLayout);

        if (RefPtr text = dynamicDowncast<Text>(*it)) {
            tearDownTextRenderer(*text, &root, builder, needsDescendantRepaintAndLayout);
            continue;
        }

        SUPPRESS_UNCOUNTED_ARG push(downcast<Element>(*it));
    }

    pop(0, needsDescendantRepaintAndLayout);

    if constexpr (scope == TeardownScope::IncludingRoot)
        tearDownLeftoverPaginationRenderersIfNeeded(root, builder);
}

void RenderTreeTeardown::tearDownRenderers(Element& root, TeardownType teardownType, RenderTreeBuilder& builder)
{
    tearDownRenderersInternal<TeardownScope::IncludingRoot>(root, teardownType, builder);
}

void RenderTreeTeardown::tearDownDescendantRenderers(Element& root, TeardownType teardownType, RenderTreeBuilder& builder)
{
    tearDownRenderersInternal<TeardownScope::DescendantsOnly>(root, teardownType, builder);
}

void RenderTreeTeardown::tearDownTextRenderer(Text& text, const ContainerNode* root, RenderTreeBuilder& builder, NeedsRepaintAndLayout needsRepaintAndLayout)
{
    auto* renderer = text.renderer();
    if (!renderer)
        return;
    if (needsRepaintAndLayout == NeedsRepaintAndLayout::Yes) {
        renderer->repaint();
        if (auto* parent = renderer->parent()) {
            parent->setChildNeedsLayout();
            parent->invalidateContentLogicalWidths();
        }
    }
    builder.destroyAndCleanUpAnonymousWrappers(*renderer, root ? root->renderer() : nullptr);
    text.setRenderer(nullptr);
}

void RenderTreeTeardown::tearDownLeftoverPaginationRenderersIfNeeded(Element& root, RenderTreeBuilder& builder)
{
    if (&root != root.document().documentElement())
        return;
    WeakPtr renderView = renderViewOf(root.document());
    for (auto* child = renderView->firstChild(); child;) {
        auto* nextSibling = child->nextSibling();
        if (is<RenderMultiColumnFlow>(*child)) {
            ASSERT(renderView->multiColumnFlow());
            renderView->clearMultiColumnFlow();
            builder.destroyAndCleanUpAnonymousWrappers(*child, root.renderer());
        } else if (is<RenderMultiColumnSet>(*child))
            builder.destroyAndCleanUpAnonymousWrappers(*child, root.renderer());
        child = nextSibling;
    }
    ASSERT(!renderView->multiColumnFlow());
}

void RenderTreeTeardown::tearDownLeftoverChildrenOfComposedTree(Element& element, RenderTreeBuilder& builder)
{
    for (RefPtr child = element.firstChild(); child; child = child->nextSibling()) {
        if (!child->renderer())
            continue;
        if (RefPtr text = dynamicDowncast<Text>(*child)) {
            tearDownTextRenderer(*text, &element, builder, NeedsRepaintAndLayout::No);
            continue;
        }
        if (RefPtr element = dynamicDowncast<Element>(*child))
            tearDownRenderers(*element, TeardownType::Full, builder);
    }
}

void RenderTreeTeardown::tearDownBeforePseudoElement(Element& element, RenderTreeBuilder& builder, WhiteSpaceAfterIt whiteSpaceAfterIt)
{
    RefPtr pseudoElement = element.beforePseudoElement();
    if (!pseudoElement)
        return;
    tearDownRenderers(*pseudoElement, TeardownType::Full, builder);
    if (whiteSpaceAfterIt == WhiteSpaceAfterIt::Stays)
        RenderTreeWhiteSpace::updateAfter(*pseudoElement, builder);
    element.clearBeforePseudoElement();
}

void RenderTreeTeardown::removeBeforePseudoElement(Element& element, RenderTreeBuilder& builder)
{
    tearDownBeforePseudoElement(element, builder, WhiteSpaceAfterIt::Stays);
}

void RenderTreeTeardown::removeAfterPseudoElement(Element& element, RenderTreeBuilder& builder)
{
    RefPtr pseudoElement = element.afterPseudoElement();
    if (!pseudoElement)
        return;
    tearDownRenderers(*pseudoElement, TeardownType::Full, builder);
    element.clearAfterPseudoElement();
}

void RenderTreeTeardown::destroyAndCancelAnimationsForSubtree(RenderElement& renderer, RenderTreeBuilder& builder)
{
    auto styleable = StyleableRenderAdapter::fromRenderer(renderer);
    if (styleable)
        cancelStyleOriginatedAnimations(*styleable);

    for (auto& descendant : descendantsOfType<RenderElement>(renderer)) {
        auto styleable = StyleableRenderAdapter::fromRenderer(descendant);
        if (styleable)
            cancelStyleOriginatedAnimations(*styleable);
    }

    builder.destroy(renderer);
}

} // namespace WebCore
