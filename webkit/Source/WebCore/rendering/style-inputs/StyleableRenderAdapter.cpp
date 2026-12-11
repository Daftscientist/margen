/*
 * Copyright (C) 2021 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleableRenderAdapter.h"

#include "AnimationEffect.h"
#include "ContainerNodeInlines.h"
#include "Element.h"
#include "KeyframeEffectStack.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElement.h"
#include "RenderElementInlines.h"
#include "RenderListItem.h"
#include "RenderListMarker.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleableInlines.h"
#include "WebAnimation.h"

namespace WebCore {
namespace RenderingIntegration {

std::optional<const Styleable> StyleableRenderAdapter::fromRenderer(const RenderElement& renderer)
{
    auto pseudoElementType = renderer.style().pseudoElementType();
    if (!pseudoElementType) {
        if (auto* element = renderer.element())
            return Styleable::fromElement(*element);
        return { };
    }

    switch (*pseudoElementType) {
    case PseudoElementType::Backdrop:
        for (auto& topLayerElement : renderer.document().topLayerElements()) {
            if (topLayerElement->renderer() && topLayerElement->renderer()->pseudoElementRenderer(PseudoElementType::Backdrop) == &renderer)
                return Styleable(topLayerElement.get(), Style::PseudoElementIdentifier { PseudoElementType::Backdrop });
        }
        break;
    case PseudoElementType::Marker: {
        auto* ancestor = renderer.parent();
        while (ancestor) {
            auto* renderListItem = dynamicDowncast<RenderListItem>(ancestor);
            if (renderListItem && ancestor->element() && renderListItem->markerRenderer() == &renderer)
                return Styleable(*ancestor->element(), Style::PseudoElementIdentifier { PseudoElementType::Marker });
            ancestor = ancestor->parent();
        }
        break;
    }
    case PseudoElementType::Checkmark:
    case PseudoElementType::PickerIcon: {
        auto* ancestor = renderer.parent();
        while (ancestor) {
            if (ancestor->element() && ancestor->pseudoElementRenderer(*pseudoElementType) == &renderer)
                return Styleable(*ancestor->element(), Style::PseudoElementIdentifier { *pseudoElementType });
            ancestor = ancestor->parent();
        }
        break;
    }
    case PseudoElementType::ViewTransitionGroup:
    case PseudoElementType::ViewTransitionImagePair:
    case PseudoElementType::ViewTransitionNew:
    case PseudoElementType::ViewTransitionOld:
        if (auto* documentElement = renderer.document().documentElement())
            return Styleable(*documentElement, renderer.style().pseudoElementIdentifier());
        break;
    case PseudoElementType::ViewTransition:
        if (auto* documentElement = renderer.document().documentElement())
            return Styleable(*documentElement, Style::PseudoElementIdentifier { PseudoElementType::ViewTransition });
        break;
    case PseudoElementType::After:
    case PseudoElementType::Before:
        if (auto* element = renderer.element())
            return Styleable::fromElement(*element);
        break;
    default:
        return std::nullopt;
    }

    return std::nullopt;
}

RenderElement* StyleableRenderAdapter::renderer(const Styleable& styleable)
{
    if (!styleable.pseudoElementIdentifier)
        return styleable.element.renderer();

    switch (styleable.pseudoElementIdentifier->type) {
    case PseudoElementType::After:
        if (auto* afterPseudoElement = styleable.element.afterPseudoElement())
            return afterPseudoElement->renderer();
        break;
    case PseudoElementType::Backdrop:
    case PseudoElementType::Checkmark:
    case PseudoElementType::PickerIcon:
        if (auto* hostRenderer = styleable.element.renderer())
            return hostRenderer->pseudoElementRenderer(styleable.pseudoElementIdentifier->type).get();
        break;
    case PseudoElementType::Before:
        if (auto* beforePseudoElement = styleable.element.beforePseudoElement())
            return beforePseudoElement->renderer();
        break;
    case PseudoElementType::Marker:
        if (auto* renderListItem = dynamicDowncast<RenderListItem>(styleable.element.renderer())) {
            auto* markerRenderer = renderListItem->markerRenderer();
            if (markerRenderer && !markerRenderer->style().hasUsedContentNone())
                return markerRenderer;
        }
        break;
    case PseudoElementType::ViewTransition:
        if (styleable.element.renderer() && styleable.element.renderer()->isDocumentElementRenderer()) {
            if (WeakPtr containingBlock = styleable.element.renderer()->view().viewTransitionContainingBlock())
                return containingBlock->firstChildBox();
        }
        break;
    case PseudoElementType::ViewTransitionGroup:
    case PseudoElementType::ViewTransitionImagePair:
    case PseudoElementType::ViewTransitionNew:
    case PseudoElementType::ViewTransitionOld: {
        if (!styleable.element.renderer() || !styleable.element.renderer()->isDocumentElementRenderer())
            return nullptr;

        // Find the right ::view-transition-group().
        WeakPtr correctGroup = styleable.element.renderer()->view().viewTransitionGroupForName(styleable.pseudoElementIdentifier->nameOrPart);
        if (!correctGroup)
            return nullptr;

        // Return early if we're looking for ::view-transition-group().
        if (styleable.pseudoElementIdentifier->type == PseudoElementType::ViewTransitionGroup)
            return correctGroup.get();

        // Go through all descendants until we find the relevant pseudo element otherwise.
        for (auto& descendant : descendantsOfType<RenderBox>(*correctGroup)) {
            if (descendant.style().pseudoElementType() == styleable.pseudoElementIdentifier->type)
                return &descendant;
        }
        break;
    }
    default:
        return nullptr;
    }

    return nullptr;
}

bool StyleableRenderAdapter::mayHaveNonZeroOpacity(const Styleable& styleable)
{
    auto* renderer = StyleableRenderAdapter::renderer(styleable);
    if (!renderer)
        return false;

    if (!renderer->style().opacity().isZero())
        return true;

    if (renderer->style().willChange().containsProperty(CSSPropertyOpacity))
        return true;

    auto* effectStack = styleable.keyframeEffectStack();
    return effectStack && effectStack->containsProperty(CSSPropertyOpacity);
}

void StyleableRenderAdapter::willChangeRenderer(const Styleable& styleable)
{
    if (auto* animations = styleable.animations()) {
        for (const auto& animation : *animations)
            animation->willChangeRenderer();
    }
}

void StyleableRenderAdapter::setCapturedInViewTransition(const Styleable& styleable, AtomString captureName)
{
    protect(styleable.element)->setViewTransitionCapturedName(styleable.pseudoElementIdentifier, captureName);
    if (CheckedPtr renderer = StyleableRenderAdapter::renderer(styleable)) {
        bool changed = renderer->setCapturedInViewTransition(!captureName.isNull());
        if (changed)
            protect(styleable.element)->invalidateStyleAndLayerComposition();
    }
}

} // namespace RenderingIntegration
} // namespace WebCore
