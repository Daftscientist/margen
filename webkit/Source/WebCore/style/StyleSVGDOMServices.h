// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "DOMSVGLayers.h"
#include <wtf/TZoneMalloc.h>

namespace WebCore {

// G3 SV2 (P0b): the style-layer side of svgdom: the computed-style reads and style services that svg/*.cpp ran directly.
// Each operation is the getter, comparison or call it replaces (DOMSVGStyleLayer, dom/DOMSVGLayers.h).
class StyleSVGDOMServices final : public DOMSVGStyleLayer {
    WTF_MAKE_TZONE_ALLOCATED(StyleSVGDOMServices);
public:
    static StyleSVGDOMServices& singleton();

    Color floodColorResolvingCurrentColor(const Style::ComputedStyle&) const final;
    Color floodColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle&) const final;
    float floodOpacity(const Style::ComputedStyle&) const final;
    bool floodColorContainsCurrentColor(const Style::ComputedStyle&) const final;
    Color lightingColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle&) const final;
    bool lightingColorContainsCurrentColor(const Style::ComputedStyle&) const final;
    Color stopColorIncludingOpacity(const Style::ComputedStyle&) const final;
    Color visitedDependentColor(const Style::ComputedStyle&) const final;
    std::optional<Path> pathFromCSSD(const Style::ComputedStyle&) const final;
    const SVGPathByteStream* pathByteStreamFromCSSD(const Style::ComputedStyle&) const final;
    String propertyValueSerialization(Element&, CSSPropertyID) final;
    Color systemColorFromKeyword(CSSValueID, OptionSet<StyleColorOptions>) final;
    void removeFontFaceForRule(Document&, StyleRuleFontFace&) final;
    CSSToLengthConversionData lengthConversionData(const Style::ComputedStyle& current, const Style::ComputedStyle* root, const Style::ComputedStyle* parent, const Element&) const final;
    double computeNonCalcLength(double, CSS::LengthUnit, const CSSToLengthConversionData&) const final;
    float xHeightOfPrimaryFont(const Style::ComputedStyle&) const final;
    ComputedStyleHandle overrideComputedStyle(Element&, const Style::ComputedStyle* parentStyle) final;

    StyleSVGDOMServices() = default; // public for NeverDestroyed; use singleton()
};

} // namespace WebCore
