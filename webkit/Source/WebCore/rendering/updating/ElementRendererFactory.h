// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "RenderPtr.h"

namespace WebCore {

class Element;
class RenderElement;
class RenderTreePosition;
class HTMLBRElement;
class HTMLButtonElement;
class HTMLFieldSetElement;
class HTMLImageElement;
class HTMLInputElement;
class HTMLMeterElement;
class HTMLProgressElement;
class HTMLSelectElement;
class HTMLTextAreaElement;
class HTMLWBRElement;
class SVGAElement;
class SVGAltGlyphElement;
class SVGCircleElement;
class SVGClipPathElement;
class SVGDefsElement;
class SVGEllipseElement;
class SVGFilterElement;
class SVGFilterPrimitiveStandardAttributes;
class SVGForeignObjectElement;
class SVGGElement;
class SVGGraphicsElement;
class SVGImageElement;
class SVGLinearGradientElement;
class SVGMarkerElement;
class SVGMaskElement;
class SVGPathElement;
class SVGPatternElement;
class SVGRadialGradientElement;
class SVGRectElement;
class SVGSVGElement;
class SVGStopElement;
class SVGSwitchElement;
class SVGSymbolElement;
class SVGTRefElement;
class SVGTSpanElement;
class SVGTextElement;
class SVGTextPathElement;
class SVGUseElement;
class SliderContainerElement;
class TextControlInnerTextElement;

namespace Style {
class ComputedStyle;
}

// G3 D4: renderer creation keyed by ElementRendererKind. createRendererForElement() switches on the kind and
// calls one createRendererFor<Kind>() per element class that overrides Element::createElementRenderer today.
// Transitional (D15): P0 defines every createRendererFor<Kind>() in ElementRendererFactory.cpp as a call of
// the old virtual. Each owning package (N1, H1, H2, H3, SV2) deletes its transitional bodies when it moves the
// real body into its own rendering/updating/ElementRendererFactory+<Group>.cpp. RenderTreeUpdater keeps
// calling the virtual until IR switches it to createRendererForElement().
RenderPtr<RenderElement> createRendererForElement(Element&, Style::ComputedStyle&&, const RenderTreePosition&);

RenderPtr<RenderElement> createRendererForGenericElement(Element&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLBRElement(HTMLBRElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLButtonElement(HTMLButtonElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLFieldSetElement(HTMLFieldSetElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLImageElement(HTMLImageElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLInputElement(HTMLInputElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLMeterElement(HTMLMeterElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLProgressElement(HTMLProgressElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLSelectElement(HTMLSelectElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLTextAreaElement(HTMLTextAreaElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForHTMLWBRElement(HTMLWBRElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSliderContainerElement(SliderContainerElement&, Style::ComputedStyle&&, const RenderTreePosition&);
// TextControlInnerContainer has no type predicate to downcast with, so it is passed as an Element.
RenderPtr<RenderElement> createRendererForTextControlInnerContainer(Element&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForTextControlInnerTextElement(TextControlInnerTextElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGAElement(SVGAElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGAltGlyphElement(SVGAltGlyphElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGCircleElement(SVGCircleElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGClipPathElement(SVGClipPathElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGDefsElement(SVGDefsElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGEllipseElement(SVGEllipseElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGFilterElement(SVGFilterElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGFilterPrimitiveStandardAttributes(SVGFilterPrimitiveStandardAttributes&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGForeignObjectElement(SVGForeignObjectElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGGElement(SVGGElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGGraphicsElement(SVGGraphicsElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGImageElement(SVGImageElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGLinearGradientElement(SVGLinearGradientElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGMarkerElement(SVGMarkerElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGMaskElement(SVGMaskElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGPathElement(SVGPathElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGPatternElement(SVGPatternElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGRadialGradientElement(SVGRadialGradientElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGRectElement(SVGRectElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGSVGElement(SVGSVGElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGStopElement(SVGStopElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGSwitchElement(SVGSwitchElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGSymbolElement(SVGSymbolElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGTRefElement(SVGTRefElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGTSpanElement(SVGTSpanElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGTextElement(SVGTextElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGTextPathElement(SVGTextPathElement&, Style::ComputedStyle&&, const RenderTreePosition&);
RenderPtr<RenderElement> createRendererForSVGUseElement(SVGUseElement&, Style::ComputedStyle&&, const RenderTreePosition&);

} // namespace WebCore
