// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

// G3 D4: one enumerator per element class that overrides Element::createElementRenderer today
// (13 html, 28 svg), plus Generic (Element's own body). The render layer's createRendererForElement()
// (rendering/updating/ElementRendererFactory.cpp) switches on it.
enum class ElementRendererKind : uint8_t {
    Generic,
    // html
    HTMLBRElement,
    HTMLButtonElement,
    HTMLFieldSetElement,
    HTMLImageElement,
    HTMLInputElement,
    HTMLMeterElement,
    HTMLProgressElement,
    HTMLSelectElement,
    HTMLTextAreaElement,
    HTMLWBRElement,
    SliderContainerElement,
    TextControlInnerContainer,
    TextControlInnerTextElement,
    // svg
    SVGAElement,
    SVGAltGlyphElement,
    SVGCircleElement,
    SVGClipPathElement,
    SVGDefsElement,
    SVGEllipseElement,
    SVGFilterElement,
    SVGFilterPrimitiveStandardAttributes,
    SVGForeignObjectElement,
    SVGGElement,
    SVGGraphicsElement,
    SVGImageElement,
    SVGLinearGradientElement,
    SVGMarkerElement,
    SVGMaskElement,
    SVGPathElement,
    SVGPatternElement,
    SVGRadialGradientElement,
    SVGRectElement,
    SVGSVGElement,
    SVGStopElement,
    SVGSwitchElement,
    SVGSymbolElement,
    SVGTRefElement,
    SVGTSpanElement,
    SVGTextElement,
    SVGTextPathElement,
    SVGUseElement,
};

} // namespace WebCore
