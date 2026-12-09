/*
 * Copyright (C) 2024-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleAnchorSessionAdapter.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "Element.h"
#include "NodeRenderStyle.h"
#include "PopoverData.h"
#include "PositionedLayoutConstraints.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleBuilderState.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDocumentScope.h"
#include "StyleableInlines.h"
#include "StyleableRenderAdapter.h"
#include <WebCore/G4AnchorGeometry.h>
#include <WebCore/G4AnchorScrollSnapshots.h>
#include <ranges>

namespace WebCore {


namespace {
class LiveAnchorEvaluationContext final : public Style::AnchorEvaluationContext {
public:
    Style::AnchorEvaluationInputs anchorInputs(const Styleable& styleable, const Element& anchorElement, std::optional<LogicalBoxAxis> axis) const final
    {
        Style::AnchorEvaluationInputs inputs;
        CheckedPtr anchored = dynamicDowncast<RenderBox>(StyleCompose::StyleableRenderAdapter::renderer(styleable));
        CheckedPtr anchor = dynamicDowncast<RenderBoxModelObject>(anchorElement.renderer());
        if (!anchored || !anchor)
            return inputs;
        CheckedPtr container = dynamicDowncast<RenderLayerModelObject>(anchored->container());
        if (!container)
            return inputs;
        auto identity = Styleable::fromElement(*const_cast<Element*>(&anchorElement));
        inputs.resolvedAnchor = Style::StyleElementIdentity { &identity.element, identity.pseudoElementIdentifier };
        inputs.anchoredWritingMode = anchored->writingMode();
        inputs.containingBlockWritingMode = container->writingMode();
        // This context is constructed for exactly one synchronous evaluate/evaluateSize
        // call below. Reuse its rectangle when evaluate asks again with the mapped axis.
        if (!m_anchorRect)
            m_anchorRect = G4AnchorGeometry::computeAnchorRectRelativeToContainingBlock(*anchor, *container, *anchored);
        inputs.anchorRect = m_anchorRect;
        if (axis) {
            PositionedLayoutConstraints constraints(*anchored, *axis);
            inputs.containingRange = constraints.containingRange();
            inputs.anchorRange = constraints.extractRange(*inputs.anchorRect);
            inputs.isOpposing = constraints.isOpposing();
            inputs.startIsBefore = constraints.startIsBefore();
            CheckedPtr defaultAnchor = G4AnchorGeometry::defaultAnchorForBox(*anchored);
            inputs.compensatesScroll = defaultAnchor && (defaultAnchor == anchor || defaultAnchor->enclosingScrollableContainer() == anchor->enclosingScrollableContainer());
        }
        return inputs;
    }
private:
    mutable std::optional<LayoutRect> m_anchorRect;
};
}

std::optional<double> StyleCompose::StyleAnchorSessionAdapter::evaluate(Style::BuilderState& state, std::optional<Style::ScopedName> name, Style::AnchorPositionEvaluator::Side side)
{
    LiveAnchorEvaluationContext context;
    return Style::AnchorPositionEvaluator::evaluate(state, name, side, context);
}

std::optional<double> StyleCompose::StyleAnchorSessionAdapter::evaluateSize(Style::BuilderState& state, std::optional<Style::ScopedName> name, std::optional<Style::AnchorSizeDimension> dimension)
{
    LiveAnchorEvaluationContext context;
    return Style::AnchorPositionEvaluator::evaluateSize(state, name, dimension, context);
}
static const RenderElement* penultimateContainingBlockChainElement(const RenderElement& descendant, const RenderElement& ancestor)
{
    auto* currentElement = &descendant;
    for (auto* nextElement = currentElement->container(); nextElement; nextElement = nextElement->container()) {
        if (nextElement == &ancestor)
            return currentElement;
        currentElement = nextElement;
    }
    return nullptr;
}

// Given an element and its anchor name, locate the closest ancestor (*) element
// that establishes an anchor scope affecting this anchor name, and return the pointer
// to such element. If no ancestor establishes an anchor scope affecting this name,
// returns nullptr.
// (*): an anchor element can also establish an anchor scope containing itself. In this
// case, the return value is itself.
static CheckedPtr<const Element> anchorScopeForAnchorName(const RenderElement& renderer, const Style::ResolvedScopedName anchorName)
{
    // Traverse up the composed tree through itself and each ancestor.
    CheckedPtr<const Element> anchorElement = renderer.element();
    ASSERT(anchorElement);
    for (CheckedPtr<const Element> currentAncestor = anchorElement; currentAncestor; currentAncestor = currentAncestor->parentElementInComposedTree()) {
        CheckedPtr currentAncestorStyle = currentAncestor->renderOrDisplayContentsStyle();
        if (!currentAncestorStyle)
            continue;
        const auto& currentAncestorAnchorScope = currentAncestorStyle->anchorScope();

        if (Style::NameScope::Type::None == currentAncestorAnchorScope.type)
            continue;

        auto styleScope = Style::Scope::forOrdinal(*currentAncestor, currentAncestorAnchorScope.scopeOrdinal);
        ASSERT(styleScope);
        if (anchorName.scopeIdentifier() != styleScope->identifier())
            continue;

        if (Style::NameScope::Type::All == currentAncestorAnchorScope.type
            || currentAncestorAnchorScope.names.contains(Style::CustomIdent { anchorName.name() }))
            return currentAncestor;
    }

    return nullptr;
}

enum class TopLayerStatus : uint8_t { Same, Lower, Higher };
static TopLayerStatus computeTopLayerStatus(const RenderElement& anchored, const RenderElement& anchor)
{
    // Two elements are in the same top layer if they have the same top layer root (including if both are none).
    // An element A is in a higher top layer than an element B if A has a top layer root, and either B has a top
    // layer root earlier in the top layer than A’s, or B doesn’t have a top layer root at all.
    // https://drafts.csswg.org/css-position-4/#top-layer

    if (!anchored.document().hasTopLayerElement())
        return TopLayerStatus::Same;

    auto topLayerRoot = [&](auto& renderer) -> const RenderLayerModelObject* {
        for (auto* layer = renderer.enclosingLayer(); layer; layer = layer->parent()) {
            if (layer->establishesTopLayer())
                return &layer->renderer();
        }
        return nullptr;
    };

    auto* anchoredRoot = topLayerRoot(anchored);
    auto* anchorRoot = topLayerRoot(anchor);
    if (anchoredRoot == anchorRoot)
        return TopLayerStatus::Same;
    if (!anchoredRoot)
        return TopLayerStatus::Lower;
    if (!anchorRoot)
        return TopLayerStatus::Higher;

    auto& topLayerElements = anchored.document().topLayerElements();
    for (auto& topLayerElement : topLayerElements) {
        if (topLayerElement.ptr() == anchoredRoot->element())
            return TopLayerStatus::Lower;
        if (topLayerElement.ptr() == anchorRoot->element())
            return TopLayerStatus::Higher;
    }
    return TopLayerStatus::Lower;
}

// See: https://drafts.csswg.org/css-anchor-position-1/#acceptable-anchor-element
static bool isAcceptableAnchorElement(const RenderBoxModelObject& anchorRenderer, const Styleable& anchorPositioned, const std::optional<Style::ResolvedScopedName> anchorName = { })
{
    // "Possible anchor is either an element or a fully styleable tree-abiding pseudo-element."
    // This always have an associated Element (for ::before/::after it is PseudoElement).
    if (!anchorRenderer.element())
        return false;

    CheckedPtr anchorPositionedRenderer = StyleCompose::StyleableRenderAdapter::renderer(anchorPositioned);
    ASSERT(anchorPositionedRenderer);

    if (anchorName) {
        // Check that anchorRenderer has the specified name.
        ASSERT(anchorRenderer.style().anchorNames().containsIf(
            [anchorName](auto& scopedName) { return scopedName.name == anchorName->name(); }
        ));

        // The anchor and anchor-positioned element must be in the same scope.
        auto anchorScopeElement = anchorScopeForAnchorName(anchorRenderer, *anchorName);
        auto anchorPositionedScopeElement = anchorScopeForAnchorName(*anchorPositionedRenderer, *anchorName);
        if (anchorScopeElement != anchorPositionedScopeElement)
            return false;
    }

    // "possible anchor is laid out strictly before positioned el, aka one of the following is true:"
    auto topLayerStatus = computeTopLayerStatus(*anchorPositionedRenderer, anchorRenderer);
    switch (topLayerStatus) {
    case TopLayerStatus::Higher:
        // "- positioned el is in a higher top layer than possible anchor"
        return true;
    case TopLayerStatus::Same: {
        // "- Both elements are in the same top layer..."
        CheckedPtr containingBlock = anchorPositionedRenderer->container();
        ASSERT(containingBlock);

        auto* penultimateElement = penultimateContainingBlockChainElement(anchorRenderer, *containingBlock);
        if (!penultimateElement)
            return false;

        if (!penultimateElement->isOutOfFlowPositioned())
            return true;

        return is_lt(renderTreeOrder(*penultimateElement, *anchorPositionedRenderer));
    }
    case TopLayerStatus::Lower:
        return false;
    }
    ASSERT_NOT_REACHED();
    return false;
}

static RefPtr<Element> findImplicitAnchor(const Styleable& anchorPositioned)
{
    auto find = [&]() -> RefPtr<Element> {
        // "The implicit anchor element of a pseudo-element is its originating element, unless otherwise specified."
        // https://drafts.csswg.org/css-anchor-position-1/#implicit
        if (anchorPositioned.pseudoElementIdentifier)
            return anchorPositioned.element;

        // https://html.spec.whatwg.org/multipage/popover.html#the-popover-attribute
        // 24. Set element's implicit anchor element to invoker.
        if (auto popoverData = anchorPositioned.element.popoverData())
            return popoverData->invoker();

        return nullptr;
    };

    if (auto implicitAnchorElement = find()) {
        // "If [a spec] defines is an implicit anchor element for query el which is an acceptable anchor element for query el, return that element."
        // https://drafts.csswg.org/css-anchor-position-1/#target
        CheckedPtr anchor = dynamicDowncast<RenderBoxModelObject>(implicitAnchorElement->renderer());
        if (anchor && isAcceptableAnchorElement(*anchor, anchorPositioned))
            return implicitAnchorElement;
    }

    return nullptr;
}

static RefPtr<Element> findLastAcceptableAnchorWithName(Style::ResolvedScopedName anchorName, const Styleable& anchorPositioned, const Style::AnchorsForAnchorName& anchorsForAnchorName)
{
    if (anchorName.name() == Style::AnchorPositionEvaluator::implicitAnchorElementName().name)
        return findImplicitAnchor(anchorPositioned);

    const auto& anchors = anchorsForAnchorName.get(anchorName);

    for (auto& anchor : anchors | std::views::reverse) {
        if (isAcceptableAnchorElement(anchor.get(), anchorPositioned, anchorName))
            return anchor->element();
    }

    return { };
}

static Style::AnchorsForAnchorName collectAnchorsForAnchorName(const Document& document)
{
    if (!renderViewOf(document))
        return { };

    Style::AnchorsForAnchorName anchorsForAnchorName;

    auto& anchors = renderViewOf(document)->anchors();
    for (auto& anchorRenderer : anchors) {
        CheckedPtr anchorElement = anchorRenderer.element();
        ASSERT(anchorElement);

        for (auto& scopedName : anchorRenderer.style().anchorNames()) {
            auto resolvedScopedName = Style::ResolvedScopedName::createFromScopedName(*anchorElement, scopedName);

            anchorsForAnchorName.ensure(resolvedScopedName, [&] {
                return Style::AnchorsForAnchorName::MappedType { };
            }).iterator->value.append(anchorRenderer);
        }
    }

    // Sort them in tree order.
    for (auto& anchors : anchorsForAnchorName.values()) {
        std::ranges::sort(anchors, [](auto& a, auto& b) {
            RefPtr aElement = a->element();
            RefPtr bElement = b->element();

            if (!aElement || !bElement)
                return false;

            return is_lt(treeOrder<ComposedTreeIncludingPseudoElements>(*aElement, *bElement));
        });
    }

    return anchorsForAnchorName;
}

static Style::AnchorElements findAnchorsForAnchorPositionedElement(const Styleable& anchorPositioned, const Style::ComputedStyle& anchorPositionedStyle, const HashSet<Style::ResolvedScopedName>& anchorNames, const Style::AnchorsForAnchorName& anchorsForAnchorName)
{
    Style::AnchorElements anchorElements;

    for (auto& anchorName : anchorNames) {
        if (!Style::AnchorPositionEvaluator::shouldResolveAnchorName(anchorPositionedStyle, anchorName))
            continue;

        auto anchor = findLastAcceptableAnchorWithName(anchorName, anchorPositioned, anchorsForAnchorName);
        anchorElements.add(anchorName, anchor);
    }

    return anchorElements;
}

void StyleCompose::StyleAnchorSessionAdapter::updateAnchorPositioningStatesAfterInterleavedLayout(Document& document, Style::AnchorPositionedStates& anchorPositionedStates)
{
    if (anchorPositionedStates.isEmpty())
        return;

    // FIXME: Make the code below oeprate on renderers (boxes) rather than elements.
    auto anchorsForAnchorName = collectAnchorsForAnchorName(document);

    auto& anchorPositionedToAnchorMap = Style::documentScope(document).anchorPositionedToAnchorMap();

    for (auto& [weakAnchorPositioned, state] : anchorPositionedStates) {
        auto anchorPositioned = weakAnchorPositioned.styleable();
        if (!anchorPositioned)
            continue;

        CheckedPtr renderer = StyleCompose::StyleableRenderAdapter::renderer(*anchorPositioned);

        switch (state->stage) {
        case Style::AnchorPositionResolutionStage::FindAnchors: {
            if (renderer) {
                // FIXME: Remove the redundant anchorElements member. The mappings are available in anchorPositionedToAnchorMap.
                state->anchorElements = findAnchorsForAnchorPositionedElement(*anchorPositioned, renderer->style(), state->anchorNames, anchorsForAnchorName);
                if (Style::AnchorPositionEvaluator::isLayoutTimeAnchorPositioned(renderer->style()))
                    renderer->setNeedsLayout();

                Vector<Style::ResolvedAnchor> anchors;
                for (auto& anchorNameAndElement : state->anchorElements) {
                    CheckedPtr anchorElement = anchorNameAndElement.value.get();
                    anchors.append(Style::ResolvedAnchor {
                        .renderer = anchorElement ? dynamicDowncast<RenderBoxModelObject>(anchorElement->renderer()) : nullptr,
                        .name = anchorNameAndElement.key
                    });
                }

                anchorPositionedToAnchorMap.set(*anchorPositioned, Style::AnchorPositionedToAnchorEntry {
                    .anchors = WTF::move(anchors)
                });
            }

            // Temporary stage, the loop below could adjust it to WaitingForAnchorToBePositioned.
            state->stage = Style::AnchorPositionResolutionStage::Resolved;
            break;
        }

        case Style::AnchorPositionResolutionStage::WaitingForAnchorToBePositioned:
            break;

        case Style::AnchorPositionResolutionStage::Resolved:
            if (auto anchoredBox = dynamicDowncast<RenderBox>(renderer))
                G4AnchorScrollSnapshots::captureScrollSnapshots(*anchoredBox, false);

            state->stage = Style::AnchorPositionResolutionStage::Positioned;
            break;

        case Style::AnchorPositionResolutionStage::Positioned:
            break;
        }
    }

    // This loop checks whether an anchor-positioned element anchors on another
    // anchor-positioned element. If so, and the anchor isn't positioned yet,
    // the anchor-positioned element has to wait until its anchor is positioned.
    // This loop is done _after_ the above loop to give anchors the change to
    // transition to Positioned.
    for (auto& [weakAnchorPositioned, state] : anchorPositionedStates) {
        auto anchorPositioned = weakAnchorPositioned.styleable();
        if (!anchorPositioned)
            continue;

        // This loop should run all the time, even when an anchor-positioned is already
        // Resolved/Positioned. It's possible an anchor it anchored to has regressed
        // back to FindAnchors (e.g because it adds a new anchor reference after
        // being Resolved/Positioned)

        CheckedPtr anchorPositionedRenderer = StyleCompose::StyleableRenderAdapter::renderer(*anchorPositioned);
        if (!anchorPositionedRenderer)
            continue;

        auto it = anchorPositionedToAnchorMap.find(*anchorPositioned);
        if (it == anchorPositionedToAnchorMap.end())
            continue;
        auto& anchorPositionedToAnchorEntry = it->value;

        bool allAnchorsPositioned = [&] () {
            for (auto& anchor : anchorPositionedToAnchorEntry.anchors) {
                CheckedPtr anchorRenderer = anchor.renderer;
                if (!anchorRenderer)
                    continue;

                auto anchorElement = StyleCompose::StyleableRenderAdapter::fromRenderer(*anchorRenderer);
                if (!anchorElement)
                    continue;

                if (auto anchorState = anchorPositionedStates.get(*anchorElement)) {
                    if (anchorState->stage < Style::AnchorPositionResolutionStage::Positioned)
                        return false;
                }
            }

            return true;
        }();

        if (allAnchorsPositioned) {
            state->stage = std::max(state->stage, Style::AnchorPositionResolutionStage::Resolved);
            if (Style::AnchorPositionEvaluator::isLayoutTimeAnchorPositioned(anchorPositionedRenderer->style()))
                anchorPositionedRenderer->setNeedsLayout();
        } else
            state->stage = Style::AnchorPositionResolutionStage::WaitingForAnchorToBePositioned;

        anchorPositionedToAnchorEntry.allAnchorsPositioned = allAnchorsPositioned;
    }
}

HashMap<WeakStyleable, size_t> StyleCompose::StyleAnchorSessionAdapter::recordLastSuccessfulPositionOptions(const SingleThreadWeakHashSet<const RenderBox>& positionTryBoxes)
{
    HashMap<WeakStyleable, size_t> lastSuccessfulPositionOptionMap;

    for (const auto& positionTryBox : positionTryBoxes) {
        auto styleable = StyleCompose::StyleableRenderAdapter::fromRenderer(positionTryBox);
        if (!styleable)
            continue;

        if (auto usedPositionOptionIndex = positionTryBox.style().usedPositionOptionIndex())
            lastSuccessfulPositionOptionMap.add(*styleable, *usedPositionOptionIndex);
    }

    return lastSuccessfulPositionOptionMap;
}

} // namespace WebCore
