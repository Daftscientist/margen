/*
 * Copyright (C) 2017-2026 Apple Inc. All rights reserved.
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
#include "RenderTreeBuilderGeneratedContent.h"

#include "ElementInlines.h"
#include "KeyframeEffectStack.h"
#include "PseudoElement.h"
#include "RenderCounter.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderImage.h"
#include "RenderQuote.h"
#include "RenderTextFragment.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"

namespace WebCore {

// Moved unchanged from stylecompose/RenderTreeUpdaterGeneratedContent.cpp (RenderTreeUpdater::GeneratedContent): creating
// the renderers of a `content` value is render-tree work that the tree builder needs for list markers and form-control
// pseudo-elements too, so it lives with the builder and the style composer calls down to it.

#if ASSERT_ENABLED
static KeyframeEffectStack* NODELETE keyframeEffectStackForPseudoElement(const Element& element, PseudoElementType pseudoElementType)
{
    if (!element.mayHaveKeyframeEffects())
        return nullptr;

    return element.keyframeEffectStack(std::optional(Style::PseudoElementIdentifier { pseudoElementType }));
}
#endif

static RenderPtr<RenderObject> createContentRenderer(const Style::Content::Text& value, const String& altText, Document& document, const Style::ComputedStyle&)
{
    if (value.text.value.isEmpty() && altText.isEmpty())
        return { };

    auto contentRenderer = createRenderer<RenderTextFragment>(document, value.text.value);
    contentRenderer->setAltText(altText);
    return contentRenderer;
}

static RenderPtr<RenderObject> createContentRenderer(const Style::Content::Image& value, const String& altText, Document& document, const Style::ComputedStyle& pseudoStyle)
{
    auto contentRenderer = createRenderer<RenderImage>(RenderObject::Type::Image, document, Style::ComputedStyle::createStyleInheritingFromPseudoStyle(pseudoStyle), value.image.value.ptr());
    contentRenderer->initializeStyle();
    contentRenderer->setAltText(altText);
    return contentRenderer;
}

static RenderPtr<RenderObject> createContentRenderer(const Style::Content::Counter& value, const String&, Document& document, const Style::ComputedStyle&)
{
    return createRenderer<RenderCounter>(document, value);
}

static RenderPtr<RenderObject> createContentRenderer(const Style::Content::Quote& value, const String&, Document& document, const Style::ComputedStyle& pseudoStyle)
{
    auto contentRenderer = createRenderer<RenderQuote>(document, Style::ComputedStyle::createStyleInheritingFromPseudoStyle(pseudoStyle), value.quote);
    contentRenderer->initializeStyle();
    return contentRenderer;
}

void RenderTreeBuilderGeneratedContent::createContentRenderers(RenderTreeBuilder& builder, RenderElement& pseudoRenderer, const Style::ComputedStyle& style, PseudoElementType pseudoElementType)
{
    if (auto* contentData = style.content().tryData()) {
        auto altText = contentData->alt.value_or(String { nullString() });
        for (auto& contentItem : contentData->visible) {
            WTF::switchOn(contentItem,
                [&](const auto& item) {
                    if (auto child = createContentRenderer(item, altText.value, pseudoRenderer.document(), style); child && pseudoRenderer.isChildAllowed(*child, style))
                        builder.attach(pseudoRenderer, WTF::move(child));
                }
            );
        }
    }
#if ASSERT_ENABLED
    else {
        auto elementIsTargetedByKeyframeEffectRequiringPseudoElement = [](const Element& element, PseudoElementType pseudoElementType) {
            if (auto* stack = keyframeEffectStackForPseudoElement(element, pseudoElementType))
                return stack->requiresPseudoElement();

            return false;
        };

        // The only valid scenario where this method is called without the "content" property being set
        // is the case where a pseudo-element has animations set on it via the Web Animations API.
        if (RefPtr pseudoElement = dynamicDowncast<PseudoElement>(pseudoRenderer.element())) {
            RefPtr hostElement = pseudoElement->hostElement();
            ASSERT(!is<PseudoElement>(hostElement));
            ASSERT(elementIsTargetedByKeyframeEffectRequiringPseudoElement(*hostElement, pseudoElementType));
        }
    }
#else
    UNUSED_PARAM(pseudoElementType);
#endif
}

void RenderTreeBuilderGeneratedContent::updateStyleForContentRenderers(RenderElement& pseudoRenderer, const Style::ComputedStyle& style)
{
    for (auto& contentRenderer : descendantsOfType<RenderElement>(pseudoRenderer)) {
        // We only manage the style for the generated content which must be images or text.
        if (!is<RenderImage>(contentRenderer) && !is<RenderQuote>(contentRenderer))
            continue;
        contentRenderer.setStyle(Style::ComputedStyle::createStyleInheritingFromPseudoStyle(style));
    }
}

void RenderTreeBuilderGeneratedContent::updateQuotes(RenderView& view, RenderTreeBuilder& builder)
{
    if (!view.hasQuotesNeedingUpdate())
        return;
    // Quotes inside a box with style containment do not count outside it.
    struct Scope {
        SingleThreadWeakPtr<const RenderElement> root;
        SingleThreadWeakPtr<RenderQuote> lastQuote;
    };
    Vector<Scope> scopes { { nullptr, nullptr } };
    // Collected first: new text can change the boxes of a first letter or a list marker.
    Vector<SingleThreadWeakPtr<RenderQuote>> quotes;
    for (auto& quote : descendantsOfType<RenderQuote>(view))
        quotes.append(quote);
    for (auto& quote : quotes) {
        if (!quote)
            continue;
        const RenderElement* scopeRoot = nullptr;
        for (auto* ancestor = quote->parent(); ancestor && !scopeRoot; ancestor = ancestor->parent()) {
            if (ancestor->shouldApplyStyleContainment())
                scopeRoot = ancestor;
        }
        while (scopes.size() > 1 && scopes.last().root != scopeRoot && !(scopes.last().root && quote->isDescendantOf(scopes.last().root.get())))
            scopes.removeLast();
        if (scopes.last().root != scopeRoot)
            scopes.append({ scopeRoot, scopes.last().lastQuote });
        quote->updateRenderer(builder, scopes.last().lastQuote.get());
        scopes.last().lastQuote = quote;
    }
    view.setHasQuotesNeedingUpdate(false);
}

} // namespace WebCore
