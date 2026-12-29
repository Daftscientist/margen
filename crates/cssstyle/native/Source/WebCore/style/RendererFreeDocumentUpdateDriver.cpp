// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RendererFreeDocumentUpdateDriver.h"

#include "CaretPosition.h"
#include "CaretPositionFromPointOptions.h"
#include "DOMAnimationLayer.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Element.h"
#include "ElementInlines.h"
#include "HTMLBodyElement.h"
#include "LayoutRect.h"
#include "PseudoElementUtilitiesInlines.h"
#include "ResolvedStyle.h"
#include "ShadowRoot.h"
#include "StyleAdjuster.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCustomStyleResolvers.h"
#include "StyleRelations.h"
#include "StyleResolver.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/SetForScope.h>

namespace WebCore {

RendererFreeDocumentUpdateDriver& RendererFreeDocumentUpdateDriver::singleton()
{
    static NeverDestroyed<RendererFreeDocumentUpdateDriver> driver;
    return driver.get();
}

bool isRendererFree(const Document& document)
{
    return &DOMLayerRegistry::style().updateDriver(const_cast<Document&>(document)) == &RendererFreeDocumentUpdateDriver::singleton();
}

Document::UpdateLayoutResult RendererFreeDocumentUpdateDriver::updateLayout(OptionSet<LayoutOptions>, const Element*)
{
    return Document::UpdateLayoutResult::NoChange;
}

Document::UpdateLayoutResult RendererFreeDocumentUpdateDriver::updateLayoutIgnorePendingStylesheets(OptionSet<LayoutOptions>, const Element*)
{
    return Document::UpdateLayoutResult::NoChange;
}

// The parts of form controls' shadow trees whose style does not come from the cascade alone (Element::customStyleKind()), such
// as the text of a text field, as the style tree resolver styles them.
static std::optional<Style::ResolvedStyle> resolveCustomStyle(Element& element, const Style::ResolutionContext& resolutionContext)
{
    if (!element.hasCustomStyleResolveCallbacks() || !resolutionContext.parentStyle)
        return std::nullopt;

    RefPtr shadowHost = element.containingShadowRoot() ? element.containingShadowRoot()->host() : nullptr;
    auto customStyle = Style::resolveCustomStyle(element.customStyleKind(), element, resolutionContext, shadowHost ? shadowHost->existingComputedStyle() : nullptr);
    if (!customStyle)
        return std::nullopt;

    // A style that no selector had a part in needs no adjusting.
    if (customStyle->matchResult) {
        Style::Adjuster adjuster(element.document(), *resolutionContext.parentStyle, resolutionContext.parentBoxStyle, &element, resolutionContext.session);
        adjuster.adjust(*customStyle->style);
    }
    return Style::ResolvedStyle { WTF::move(customStyle->style), WTF::move(customStyle->relations), WTF::move(customStyle->matchResult) };
}

// The style the composer's driver resolves for a document with no living render tree, without the parts that need one:
// no document style rebuild (that is the render view's style) and no style update to commit relations through, so the
// relations go to the styles the elements already have (only display: contents elements have one; no element has a
// renderer). The root element's style (what rem units and the root's inherited values read) is its computed style, as
// there is no renderer to hold it: the caller resolves ancestors first, so it is up to date.
// Each style is a style change event for the element's animations: the animation layer updates its CSS transitions and
// animations and applies its animations to the style (DOMAnimationLayer::animateRendererFreeStyle), as the style tree
// resolver does for a document with a render tree.
ComputedStyleHandle RendererFreeDocumentUpdateDriver::styleForElementIgnoringPendingStylesheets(Element& element, const Style::ComputedStyle* parentStyle, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    ASSERT(!element.isPseudoElement() || !pseudoElementIdentifier);
    ASSERT(!pseudoElementIdentifier || parentStyle);

    Ref document = element.document();
    SetForScope ignorePendingStylesheets(document->m_ignorePendingStylesheets, true);
    Ref resolver = element.styleResolver();

    const Style::ComputedStyle* documentElementStyle = nullptr;
    if (RefPtr documentElement = document->documentElement(); documentElement && documentElement != &element)
        documentElementStyle = documentElement->existingComputedStyle();

    Style::ResolutionContext resolutionContext { parentStyle, nullptr, documentElementStyle };
    auto& animation = DOMLayerRegistry::animation();
    auto customStyle = resolveCustomStyle(element, resolutionContext);
    auto elementStyle = customStyle ? WTF::move(*customStyle) : resolver->styleForElement(element, resolutionContext);
    if (pseudoElementIdentifier) {
        auto type = pseudoElementIdentifier->type;
        // ::first-line has no box to depend on: its computed style is there also where the element has no first line.
        if (type == PseudoElementType::FirstLetter && elementStyle.style && !Style::supportsFirstLineAndLetterPseudoElement(*elementStyle.style))
            return { };

        auto style = resolver->styleForPseudoElement(element, { *pseudoElementIdentifier }, resolutionContext);
        if (!style)
            return { };
        return animation.animateRendererFreeStyle(element, pseudoElementIdentifier, ComputedStyleHandle(style->style.release()), resolutionContext);
    }

    if (elementStyle.relations) {
        Style::commitRelations(WTF::move(elementStyle.relations), [](Element& target) {
            return const_cast<Style::ComputedStyle*>(target.renderOrDisplayContentsStyle());
        });
    }

    // For color: -webkit-text, which tables have in quirks mode. The style tree resolver sets it here too.
    if (&element == document->body())
        document->setTextColor(elementStyle.style->visitedDependentColor());

    return animation.animateRendererFreeStyle(element, std::nullopt, ComputedStyleHandle(elementStyle.style.release()), resolutionContext);
}

CompositeOperator RendererFreeDocumentUpdateDriver::compositeOperatorForBackgroundColor(const Color&, const RenderElement&) const
{
    return CompositeOperator::SourceOver;
}

Document::RegionFixedPair RendererFreeDocumentUpdateDriver::absoluteRegionForWheelEventTargets()
{
    return { };
}

RefPtr<CaretPosition> RendererFreeDocumentUpdateDriver::caretPositionFromPoint(double, double, CaretPositionFromPointOptions)
{
    return nullptr;
}

Variant<Document::SkipTransition, Vector<AtomString>> RendererFreeDocumentUpdateDriver::resolveViewTransitionRule()
{
    return Document::SkipTransition { };
}

LayoutRect RendererFreeDocumentUpdateDriver::absoluteEventHandlerBounds(bool& includesFixedPositionElements)
{
    includesFixedPositionElements = false;
    return { };
}

// As the composer's callback disabler: only the outermost suspension decides whether its end drains the queue.
auto RendererFreeDocumentUpdateDriver::suspendPostResolutionCallbacks(bool drainCallbacks) -> PostResolutionToken
{
    if (!m_postResolutionSuspensionCount)
        m_drainWhenResumed = drainCallbacks;
    return ++m_postResolutionSuspensionCount;
}

void RendererFreeDocumentUpdateDriver::resumePostResolutionCallbacks(PostResolutionToken)
{
    ASSERT(m_postResolutionSuspensionCount);
    if (--m_postResolutionSuspensionCount || !m_drainWhenResumed)
        return;
    runPostResolutionCallbacks();
}

void RendererFreeDocumentUpdateDriver::deprecatedQueuePostResolutionCallback(Function<void()>&& callback)
{
    m_postResolutionCallbacks.append(WTF::move(callback));
    if (!m_postResolutionSuspensionCount)
        runPostResolutionCallbacks();
}

void RendererFreeDocumentUpdateDriver::runPostResolutionCallbacks()
{
    // A callback can queue another one; run until none is left.
    while (!m_postResolutionCallbacks.isEmpty()) {
        auto callbacks = std::exchange(m_postResolutionCallbacks, { });
        for (auto& callback : callbacks)
            callback();
    }
}

} // namespace WebCore
