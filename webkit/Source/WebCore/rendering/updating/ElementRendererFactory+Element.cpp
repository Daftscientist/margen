// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "ElementRareData.h"
#include "ElementRendererUpdate.h"
#include "KeyframeEffectStack.h"
#include "PseudoElement.h"
#include "PseudoElementUtilitiesInlines.h"
#include "RenderElement.h"
#include "RenderSVGDOMUpdates.h"
#include "RenderTreePosition.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {

// G3 N1 (D4): the render-layer bodies of Element and PseudoElement, moved out of dom/Element.cpp and dom/PseudoElement.cpp.
// Transitional (D15): both are still virtuals of Element (the factory's Generic case calls createElementRenderer()), so the
// vtable of Element refers to this TU until Z removes the virtual.

RenderPtr<RenderElement> Element::createElementRenderer(Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return RenderElement::createFor(*this, WTF::move(style));
}

bool PseudoElement::rendererIsNeeded(const Style::ComputedStyle& style)
{
    if (Style::pseudoElementRendererIsNeeded(style))
        return true;

    if (RefPtr element = m_hostElement.get()) {
        if (auto* stack = element->keyframeEffectStack(Style::PseudoElementIdentifier { pseudoElementType() }))
            return stack->requiresPseudoElement();
    }
    return false;
}

// RenderTreeUpdater stores the style of an element that has display:contents or display:none (it has no renderer to hold
// it). The std::unique_ptr<Style::ComputedStyle> parameter needs the complete style type, so the body lives here.
void Element::storeDisplayContentsOrNoneStyle(std::unique_ptr<Style::ComputedStyle> style)
{
    // This is used by RenderTreeUpdater to store the style for Elements with display:{contents|none}.
    // Normally style is held in renderers but display:contents doesn't generate one.
    // This is kept distinct from ElementRareData::computedStyle() which can update outside style resolution.
    // This way renderOrDisplayContentsStyle() always returns consistent styles matching the rendering state.
    ASSERT(style && (style->display() == Style::DisplayType::Contents || style->display() == Style::DisplayType::None));
    ASSERT(!renderer() || isPseudoElement());
    ensureElementRareData().setDisplayContentsOrNoneStyle(ComputedStyleHandle(style.release()));
}

// G3 C4b: the element -> renderer notifications of the top layer (Element::addToTopLayer, removeFromTopLayer), delivered
// through RendererHandle::elementStateDidChange(). Other renderer classes override it for their own notifications.
void RenderElement::elementStateDidChange(ElementRendererUpdate update)
{
    switch (update) {
    case ElementRendererUpdate::TopLayerWillChange:
        establishesTopLayerWillChange();
        return;
    case ElementRendererUpdate::TopLayerDidChange:
        establishesTopLayerDidChange();
        return;
    default:
        // G3 SV2 (P0b): the SVG notifications of ElementRendererUpdate.
        if (dispatchSVGElementStateDidChange(*this, update))
            return;
        RenderObject::elementStateDidChange(update);
        return;
    }
}

} // namespace WebCore
