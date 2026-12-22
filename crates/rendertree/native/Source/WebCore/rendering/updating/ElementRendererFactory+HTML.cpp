// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ElementRendererFactory.h"

#include "HTMLBRElement.h"
#include "HTMLImageElement.h"
#include "HTMLWBRElement.h"
#include "RenderElement.h"
#include "RenderImage.h"
#include "RenderLineBreak.h"
#include "RenderTreePosition.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {

// G3 H3 (D4): the renderer creation of the HTML elements that H3 owns, moved from HTMLBRElement,
// HTMLWBRElement and HTMLImageElement. Each element's rendererKind() selects it in createRendererForElement().

RenderPtr<RenderElement> createRendererForHTMLBRElement(HTMLBRElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (RenderElement::isContentDataSupported(style.content()))
        return RenderElement::createFor(element, WTF::move(style));

    return createRenderer<RenderLineBreak>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForHTMLImageElement(HTMLImageElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    if (style.content().isData())
        return RenderElement::createFor(element, WTF::move(style));

    return createRenderer<RenderImage>(RenderObject::Type::Image, element, WTF::move(style), nullptr, element.imageDevicePixelRatio());
}

RenderPtr<RenderElement> createRendererForHTMLWBRElement(HTMLWBRElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderLineBreak>(element, WTF::move(style));
}

} // namespace WebCore
