// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "StyleSVGDOMServices.h"

#include "CSSFontFaceSet.h"
#include "CSSFontSelector.h"
#include "CSSSerializationContext.h"
#include "ComputedStyleHandle.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "FontMetrics.h"
#include "NodeInlines.h"
#include "Path.h"
#include "ResolvedStyle.h"
#include "StyleColor.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDOMServices.h"
#include "StyleKeywordColor.h"
#include "StyleLengthResolution.h"
#include "StylePathComputation.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleResolutionContexts.h"
#include "StyleResolver.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(StyleSVGDOMServices);

StyleSVGDOMServices& StyleSVGDOMServices::singleton()
{
    static NeverDestroyed<StyleSVGDOMServices> services;
    return services;
}

Color StyleSVGDOMServices::floodColorResolvingCurrentColor(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return style.floodColorResolvingCurrentColor();
}

Color StyleSVGDOMServices::floodColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return style.floodColorResolvingCurrentColorApplyingColorFilter();
}

float StyleSVGDOMServices::floodOpacity(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return Style::evaluate<float>(style.floodOpacity());
}

bool StyleSVGDOMServices::floodColorContainsCurrentColor(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return style.floodColor().containsCurrentColor();
}

Color StyleSVGDOMServices::lightingColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return style.lightingColorResolvingCurrentColorApplyingColorFilter();
}

bool StyleSVGDOMServices::lightingColorContainsCurrentColor(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return style.lightingColor().containsCurrentColor();
}

Color StyleSVGDOMServices::stopColorIncludingOpacity(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    auto stopColor = style.stopColorResolvingCurrentColor();
    return stopColor.colorWithAlphaMultipliedBy(Style::evaluate<float>(style.stopOpacity()));
}

Color StyleSVGDOMServices::visitedDependentColor(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    return style.visitedDependentColor();
}

std::optional<Path> StyleSVGDOMServices::pathFromCSSD(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    if (auto& pathFunction = style.d().tryPath())
        return Style::path(pathFunction->parameters, FloatRect { }, style.usedZoomForLength());
    return std::nullopt;
}

const SVGPathByteStream* StyleSVGDOMServices::pathByteStreamFromCSSD(const Style::ComputedStyle& style) const
{
    CheckedRef protectedStyle { style };
    if (auto& pathFunction = style.d().tryPath())
        return &pathFunction->parameters.data.byteStream;
    return nullptr;
}

String StyleSVGDOMServices::propertyValueSerialization(Element& element, CSSPropertyID id)
{
    // The resolved value, after a layout update, as getComputedStyle() serializes it: the style composer's used-value
    // extractor answers through the style layer's computed-value provider.
    static const std::optional<Style::PseudoElementIdentifier> noPseudoElement;
    DOMStyleLayer::ComputedStyleTarget target { element, false, noPseudoElement };
    return StyleDOMServices::singleton().computedPropertyValueSerialization(target, id, CSS::defaultSerializationContext(), DOMStyleLayer::ComputedStyleLayout::Yes, DOMStyleLayer::ComputedStyleValueType::Resolved);
}

Color StyleSVGDOMServices::systemColorFromKeyword(CSSValueID keyword, OptionSet<StyleColorOptions> options)
{
    return Style::colorFromKeyword(keyword, options);
}

// P0b (Z): the body of SVGElementRareData::overrideComputedStyle that resolved through Element::styleResolver().
ComputedStyleHandle StyleSVGDOMServices::overrideComputedStyle(Element& element, const Style::ComputedStyle* parentStyle)
{
    // The style computed here contains no CSS Animations/Transitions or SMIL induced rules - this is needed to compute the "base value" for the SMIL animation sandwhich model.
    return ComputedStyleHandle(protect(element.styleResolver())->styleForElement(element, { parentStyle }, RuleMatchingBehavior::MatchAllRulesExcludingSMIL).style.release());
}

void StyleSVGDOMServices::removeFontFaceForRule(Document& document, StyleRuleFontFace& rule)
{
    Ref fontFaceSet = downcast<CSSFontSelector>(*document.fontSelector()).cssFontFaceSet();
    if (RefPtr fontFace = fontFaceSet->lookUpByCSSConnection(rule))
        fontFaceSet->remove(*fontFace);
}

CSSToLengthConversionData StyleSVGDOMServices::lengthConversionData(const Style::ComputedStyle& current, const Style::ComputedStyle* root, const Style::ComputedStyle* parent, const Element& element) const
{
    return Style::conversionDataForStyle(current, root, parent, &element.document(), &element);
}

double StyleSVGDOMServices::computeNonCalcLength(double value, CSS::LengthUnit unit, const CSSToLengthConversionData& conversionData) const
{
    return Style::computeNonCalcLengthDouble(value, unit, conversionData);
}

float StyleSVGDOMServices::xHeightOfPrimaryFont(const Style::ComputedStyle& style) const
{
    return style.metricsOfPrimaryFont().xHeight().value_or(0);
}

} // namespace WebCore
