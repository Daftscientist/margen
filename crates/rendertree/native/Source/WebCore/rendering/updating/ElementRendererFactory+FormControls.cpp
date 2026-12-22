// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ElementRendererFactory.h"

#include "HTMLButtonElement.h"
#include "HTMLFieldSetElement.h"
#include "HTMLMeterElement.h"
#include "HTMLProgressElement.h"
#include "HTMLSelectElement.h"
#include "FormControlTheme.h"
#include "RenderTreeTheme.h"
#include "RenderButton.h"
#include "RenderElement.h"
#include "RenderListBox.h"
#include "RenderMenuList.h"
#include "RenderMeter.h"
#include "RenderProgress.h"
#include "RenderTreePosition.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {

// G3 H2 (D4): the renderer creation bodies of the form controls, moved unchanged out of HTMLSelectElement, HTMLButtonElement,
// HTMLFieldSetElement, HTMLProgressElement and HTMLMeterElement. Where a body fell back to the base class
// (HTMLElement::createElementRenderer, HTMLFormControlElement::createElementRenderer) it calls RenderElement::createFor(), which is
// the body of Element::createElementRenderer that both resolve to.

RenderPtr<RenderElement> createRendererForHTMLSelectElement(HTMLSelectElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (element.usesMenuList()) {
        if (style.usedAppearance() == StyleAppearance::Base)
            return RenderElement::createFor(element, WTF::move(style));
        return createRenderer<RenderMenuList>(element, WTF::move(style));
    }
    return createRenderer<RenderListBox>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForHTMLButtonElement(HTMLButtonElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    // https://html.spec.whatwg.org/multipage/rendering.html#button-layout
    if (style.display().isFlexibleOrGridFormattingContextBox())
        return RenderElement::createFor(element, WTF::move(style));
    return createRenderer<RenderButton>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForHTMLFieldSetElement(HTMLFieldSetElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    // Fieldsets should make a block flow if display: inline, table types, or deprecated flex types are set.
    return RenderElement::createFor(element, WTF::move(style), { RenderElement::ConstructBlockLevelRendererFor::Inline, RenderElement::ConstructBlockLevelRendererFor::TableOrTablePart, RenderElement::ConstructBlockLevelRendererFor::DeprecatedFlexBox });
}

RenderPtr<RenderElement> createRendererForHTMLProgressElement(HTMLProgressElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (!style.hasUsedAppearance())
        return RenderElement::createFor(element, WTF::move(style));

    return createRenderer<RenderProgress>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForHTMLMeterElement(HTMLMeterElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (!RenderTreeTheme::singleton().formControlTheme().supportsMeter(style.usedAppearance()))
        return RenderElement::createFor(element, WTF::move(style));

    return createRenderer<RenderMeter>(element, WTF::move(style));
}

} // namespace WebCore
