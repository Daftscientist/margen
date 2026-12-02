// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ElementRendererFactory.h"

#include "ElementRendererKind.h"
#include "RenderElement.h"
#include "RenderTreePosition.h"
#include "StyleComputedStyle.h"
#include "HTMLBRElement.h"
#include "HTMLButtonElement.h"
#include "HTMLFieldSetElement.h"
#include "HTMLImageElement.h"
#include "HTMLInputElement.h"
#include "HTMLMeterElement.h"
#include "HTMLProgressElement.h"
#include "HTMLSelectElement.h"
#include "HTMLTextAreaElement.h"
#include "HTMLWBRElement.h"
#include "SVGAElement.h"
#include "SVGAltGlyphElement.h"
#include "SVGCircleElement.h"
#include "SVGClipPathElement.h"
#include "SVGDefsElement.h"
#include "SVGEllipseElement.h"
#include "SVGFilterElement.h"
#include "SVGFilterPrimitiveStandardAttributes.h"
#include "SVGForeignObjectElement.h"
#include "SVGGElement.h"
#include "SVGGraphicsElement.h"
#include "SVGImageElement.h"
#include "SVGLinearGradientElement.h"
#include "SVGMarkerElement.h"
#include "SVGMaskElement.h"
#include "SVGPathElement.h"
#include "SVGPatternElement.h"
#include "SVGRadialGradientElement.h"
#include "SVGRectElement.h"
#include "SVGSVGElement.h"
#include "SVGStopElement.h"
#include "SVGSwitchElement.h"
#include "SVGSymbolElement.h"
#include "SVGTRefElement.h"
#include "SVGTSpanElement.h"
#include "SVGTextElement.h"
#include "SVGTextPathElement.h"
#include "SVGUseElement.h"
#include "SVGElementTypeHelpers.h"
#include "SliderThumbElement.h"
#include "TextControlInnerElements.h"

namespace WebCore {

// Transitional (D15): Element::rendererKind() does not exist yet (N1 adds it, with one override per class).
// Until then the kind is derived from the element's type, most derived class first, which is the override the
// virtual createElementRenderer() dispatches to. N1 replaces this function with element.rendererKind().
static ElementRendererKind transitionalRendererKind(Element& element)
{
    if (is<HTMLBRElement>(element))
        return ElementRendererKind::HTMLBRElement;
    if (is<HTMLButtonElement>(element))
        return ElementRendererKind::HTMLButtonElement;
    if (is<HTMLFieldSetElement>(element))
        return ElementRendererKind::HTMLFieldSetElement;
    if (is<HTMLImageElement>(element))
        return ElementRendererKind::HTMLImageElement;
    if (is<HTMLInputElement>(element))
        return ElementRendererKind::HTMLInputElement;
    if (is<HTMLMeterElement>(element))
        return ElementRendererKind::HTMLMeterElement;
    if (is<HTMLProgressElement>(element))
        return ElementRendererKind::HTMLProgressElement;
    if (is<HTMLSelectElement>(element))
        return ElementRendererKind::HTMLSelectElement;
    if (is<HTMLTextAreaElement>(element))
        return ElementRendererKind::HTMLTextAreaElement;
    if (is<HTMLWBRElement>(element))
        return ElementRendererKind::HTMLWBRElement;
    if (is<SliderContainerElement>(element))
        return ElementRendererKind::SliderContainerElement;
    if (is<TextControlInnerTextElement>(element))
        return ElementRendererKind::TextControlInnerTextElement;
    if (is<SVGAElement>(element))
        return ElementRendererKind::SVGAElement;
    if (is<SVGAltGlyphElement>(element))
        return ElementRendererKind::SVGAltGlyphElement;
    if (is<SVGCircleElement>(element))
        return ElementRendererKind::SVGCircleElement;
    if (is<SVGClipPathElement>(element))
        return ElementRendererKind::SVGClipPathElement;
    if (is<SVGDefsElement>(element))
        return ElementRendererKind::SVGDefsElement;
    if (is<SVGEllipseElement>(element))
        return ElementRendererKind::SVGEllipseElement;
    if (is<SVGFilterElement>(element))
        return ElementRendererKind::SVGFilterElement;
    if (is<SVGForeignObjectElement>(element))
        return ElementRendererKind::SVGForeignObjectElement;
    if (is<SVGGElement>(element))
        return ElementRendererKind::SVGGElement;
    if (is<SVGImageElement>(element))
        return ElementRendererKind::SVGImageElement;
    if (is<SVGLinearGradientElement>(element))
        return ElementRendererKind::SVGLinearGradientElement;
    if (is<SVGMarkerElement>(element))
        return ElementRendererKind::SVGMarkerElement;
    if (is<SVGMaskElement>(element))
        return ElementRendererKind::SVGMaskElement;
    if (is<SVGPathElement>(element))
        return ElementRendererKind::SVGPathElement;
    if (is<SVGPatternElement>(element))
        return ElementRendererKind::SVGPatternElement;
    if (is<SVGRadialGradientElement>(element))
        return ElementRendererKind::SVGRadialGradientElement;
    if (is<SVGRectElement>(element))
        return ElementRendererKind::SVGRectElement;
    if (is<SVGSVGElement>(element))
        return ElementRendererKind::SVGSVGElement;
    if (is<SVGStopElement>(element))
        return ElementRendererKind::SVGStopElement;
    if (is<SVGSwitchElement>(element))
        return ElementRendererKind::SVGSwitchElement;
    if (is<SVGSymbolElement>(element))
        return ElementRendererKind::SVGSymbolElement;
    if (is<SVGTRefElement>(element))
        return ElementRendererKind::SVGTRefElement;
    if (is<SVGTSpanElement>(element))
        return ElementRendererKind::SVGTSpanElement;
    if (is<SVGTextElement>(element))
        return ElementRendererKind::SVGTextElement;
    if (is<SVGTextPathElement>(element))
        return ElementRendererKind::SVGTextPathElement;
    if (is<SVGUseElement>(element))
        return ElementRendererKind::SVGUseElement;
    if (is<SVGFilterPrimitiveStandardAttributes>(element))
        return ElementRendererKind::SVGFilterPrimitiveStandardAttributes;
    if (is<SVGGraphicsElement>(element))
        return ElementRendererKind::SVGGraphicsElement;
    return ElementRendererKind::Generic;
}

RenderPtr<RenderElement> createRendererForElement(Element& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    switch (transitionalRendererKind(element)) {
    case ElementRendererKind::Generic:
        return createRendererForGenericElement(element, WTF::move(style), position);
    case ElementRendererKind::HTMLBRElement:
        return createRendererForHTMLBRElement(downcast<HTMLBRElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLButtonElement:
        return createRendererForHTMLButtonElement(downcast<HTMLButtonElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLFieldSetElement:
        return createRendererForHTMLFieldSetElement(downcast<HTMLFieldSetElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLImageElement:
        return createRendererForHTMLImageElement(downcast<HTMLImageElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLInputElement:
        return createRendererForHTMLInputElement(downcast<HTMLInputElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLMeterElement:
        return createRendererForHTMLMeterElement(downcast<HTMLMeterElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLProgressElement:
        return createRendererForHTMLProgressElement(downcast<HTMLProgressElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLSelectElement:
        return createRendererForHTMLSelectElement(downcast<HTMLSelectElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLTextAreaElement:
        return createRendererForHTMLTextAreaElement(downcast<HTMLTextAreaElement>(element), WTF::move(style), position);
    case ElementRendererKind::HTMLWBRElement:
        return createRendererForHTMLWBRElement(downcast<HTMLWBRElement>(element), WTF::move(style), position);
    case ElementRendererKind::SliderContainerElement:
        return createRendererForSliderContainerElement(downcast<SliderContainerElement>(element), WTF::move(style), position);
    case ElementRendererKind::TextControlInnerTextElement:
        return createRendererForTextControlInnerTextElement(downcast<TextControlInnerTextElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGAElement:
        return createRendererForSVGAElement(downcast<SVGAElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGAltGlyphElement:
        return createRendererForSVGAltGlyphElement(downcast<SVGAltGlyphElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGCircleElement:
        return createRendererForSVGCircleElement(downcast<SVGCircleElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGClipPathElement:
        return createRendererForSVGClipPathElement(downcast<SVGClipPathElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGDefsElement:
        return createRendererForSVGDefsElement(downcast<SVGDefsElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGEllipseElement:
        return createRendererForSVGEllipseElement(downcast<SVGEllipseElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGFilterElement:
        return createRendererForSVGFilterElement(downcast<SVGFilterElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGFilterPrimitiveStandardAttributes:
        return createRendererForSVGFilterPrimitiveStandardAttributes(downcast<SVGFilterPrimitiveStandardAttributes>(element), WTF::move(style), position);
    case ElementRendererKind::SVGForeignObjectElement:
        return createRendererForSVGForeignObjectElement(downcast<SVGForeignObjectElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGGElement:
        return createRendererForSVGGElement(downcast<SVGGElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGGraphicsElement:
        return createRendererForSVGGraphicsElement(downcast<SVGGraphicsElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGImageElement:
        return createRendererForSVGImageElement(downcast<SVGImageElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGLinearGradientElement:
        return createRendererForSVGLinearGradientElement(downcast<SVGLinearGradientElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGMarkerElement:
        return createRendererForSVGMarkerElement(downcast<SVGMarkerElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGMaskElement:
        return createRendererForSVGMaskElement(downcast<SVGMaskElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGPathElement:
        return createRendererForSVGPathElement(downcast<SVGPathElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGPatternElement:
        return createRendererForSVGPatternElement(downcast<SVGPatternElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGRadialGradientElement:
        return createRendererForSVGRadialGradientElement(downcast<SVGRadialGradientElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGRectElement:
        return createRendererForSVGRectElement(downcast<SVGRectElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGSVGElement:
        return createRendererForSVGSVGElement(downcast<SVGSVGElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGStopElement:
        return createRendererForSVGStopElement(downcast<SVGStopElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGSwitchElement:
        return createRendererForSVGSwitchElement(downcast<SVGSwitchElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGSymbolElement:
        return createRendererForSVGSymbolElement(downcast<SVGSymbolElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGTRefElement:
        return createRendererForSVGTRefElement(downcast<SVGTRefElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGTSpanElement:
        return createRendererForSVGTSpanElement(downcast<SVGTSpanElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGTextElement:
        return createRendererForSVGTextElement(downcast<SVGTextElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGTextPathElement:
        return createRendererForSVGTextPathElement(downcast<SVGTextPathElement>(element), WTF::move(style), position);
    case ElementRendererKind::SVGUseElement:
        return createRendererForSVGUseElement(downcast<SVGUseElement>(element), WTF::move(style), position);
    case ElementRendererKind::TextControlInnerContainer:
        // Not produced by the transitional classifier (no type predicate); reached once N1 adds rendererKind().
        return createRendererForTextControlInnerContainer(element, WTF::move(style), position);
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// Transitional bodies (D15): each calls the old virtual. The owning package deletes its body here when it moves
// the real one into its own TU (N1: Generic; H1, H2, H3: html kinds; SV2: svg kinds).
RenderPtr<RenderElement> createRendererForGenericElement(Element& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return element.createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLBRElement(HTMLBRElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLButtonElement(HTMLButtonElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLFieldSetElement(HTMLFieldSetElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLImageElement(HTMLImageElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLInputElement(HTMLInputElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLMeterElement(HTMLMeterElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLProgressElement(HTMLProgressElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLSelectElement(HTMLSelectElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLTextAreaElement(HTMLTextAreaElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForHTMLWBRElement(HTMLWBRElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSliderContainerElement(SliderContainerElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForTextControlInnerContainer(Element& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForTextControlInnerTextElement(TextControlInnerTextElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGAElement(SVGAElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGAltGlyphElement(SVGAltGlyphElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGCircleElement(SVGCircleElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGClipPathElement(SVGClipPathElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGDefsElement(SVGDefsElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGEllipseElement(SVGEllipseElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGFilterElement(SVGFilterElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGFilterPrimitiveStandardAttributes(SVGFilterPrimitiveStandardAttributes& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGForeignObjectElement(SVGForeignObjectElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGGElement(SVGGElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGGraphicsElement(SVGGraphicsElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGImageElement(SVGImageElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGLinearGradientElement(SVGLinearGradientElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGMarkerElement(SVGMarkerElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGMaskElement(SVGMaskElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGPathElement(SVGPathElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGPatternElement(SVGPatternElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGRadialGradientElement(SVGRadialGradientElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGRectElement(SVGRectElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGSVGElement(SVGSVGElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGStopElement(SVGStopElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGSwitchElement(SVGSwitchElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGSymbolElement(SVGSymbolElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGTRefElement(SVGTRefElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGTSpanElement(SVGTSpanElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGTextElement(SVGTextElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGTextPathElement(SVGTextPathElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

RenderPtr<RenderElement> createRendererForSVGUseElement(SVGUseElement& element, Style::ComputedStyle&& style, const RenderTreePosition& position)
{
    return static_cast<Element&>(element).createElementRenderer(WTF::move(style), position);
}

} // namespace WebCore
