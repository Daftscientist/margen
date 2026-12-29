/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2004-2005 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2006, 2007 Nicholas Shanks (webkit@nickshanks.com)
 * Copyright (C) 2005-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2007 Alexey Proskuryakov <ap@webkit.org>
 * Copyright (C) 2007, 2008 Eric Seidel <eric@webkit.org>
 * Copyright (C) 2008, 2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 * Copyright (c) 2011, Code Aurora Forum. All rights reserved.
 * Copyright (C) Research In Motion Limited 2011. All rights reserved.
 * Copyright (C) 2012, 2013 Google Inc. All rights reserved.
 * Copyright (C) 2014 Igalia S.L.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "StyleBuilderState.h"
#include "StyleBuilderStateInlines.h"
#include "Styleable.h"

#include "CSSCalcRandomCachingKey.h"
#include "CSSColorImageValue.h"
#include "CSSColorValue.h"
#include "CSSCrossfadeValue.h"
#include "CSSCursorImageValue.h"
#include "CSSFilterImageValue.h"
#include "CSSFontSelector.h"
#include "CSSFunctionValue.h"
#include "CSSGradientValue.h"
#include "CSSImageSetValue.h"
#include "CSSImageValue.h"
#include "CSSLightDarkImageValue.h"
#include "CSSNamedImageValue.h"
#include "CSSPaintImageValue.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "ElementTraversal.h"
#include "FontCache.h"
#include "FontKeywordSizeInlines.h"
#include "HTMLElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGSVGElement.h"
#include "Settings.h"
#include "StyleBuilder.h"
#include "StyleCachedImage.h"
#include "StyleColor.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleImageCreation.h"
#include "StyleCrossfadeImage.h"
#include "StyleCursorImage.h"
#include "StyleCustomPropertyRegistry.h"
#include "StyleFilterImage.h"
#include "StyleFontSizeFunctions.h"
#include "StyleGeneratedImage.h"
#include "StyleGradientImage.h"
#include "StyleImageSet.h"
#include "StyleLocalPropertyRegistry.h"
#include "StyleNamedImage.h"
#include "StylePaintImage.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleScope.h"
#include "StyleTheme.h"

#include "StyleEnvironment.h"

namespace WebCore {
namespace Style {

WTF_MAKE_TZONE_ALLOCATED_IMPL(BuilderState);

StyleAnchorPositionedStates* BuilderState::anchorPositionedStates()
{
    return m_context.session ? &m_context.session->anchorPositionedStates : nullptr;
}

BuilderState::BuilderState(ComputedStyle& style, BuilderContext&& context)
    : m_style(style)
    , m_context(WTF::move(context))
    , m_resolutionContext(*this)
    , m_cssToLengthConversionData(m_resolutionContext)
{
}

const CSSRegisteredCustomProperty* BuilderState::registeredProperty(const AtomString& name) const
{
    if (m_context.localPropertyRegistry)
        return m_context.localPropertyRegistry->get(name);
    return document().customPropertyRegistry().get(name);
}

bool BuilderState::isDeclaredByFunction(const AtomString& name) const
{
    return m_context.localPropertyRegistry && m_context.localPropertyRegistry->declares(name);
}

const CSSRegisteredCustomProperty* BuilderState::registeredPropertyForStyleQuery(const AtomString& name) const
{
    auto* callingContextBuilder = m_context.callingContextBuilder;
    if (!callingContextBuilder || !m_context.localPropertyRegistry || m_context.localPropertyRegistry->declares(name))
        return registeredProperty(name);
    return callingContextBuilder->state().registeredPropertyForStyleQuery(name);
}

static bool isFontProperty(CSSPropertyID property)
{
    switch (property) {
    case CSSPropertyFontFamily:
    case CSSPropertyFontFeatureSettings:
    case CSSPropertyFontPalette:
    case CSSPropertyFontSize:
    case CSSPropertyFontSizeAdjust:
    case CSSPropertyFontStyle:
    case CSSPropertyFontVariantAlternates:
    case CSSPropertyFontVariationSettings:
    case CSSPropertyFontWeight:
    case CSSPropertyFontWidth:
        return true;
    default:
        return false;
    }
}

bool BuilderState::isResolvingFontProperty() const
{
    // The property is current while its own value is resolved. Below it, while a custom property that the value refers to
    // is, only the set of properties in progress has it.
    if (m_currentProperty && isFontProperty(m_currentProperty->id))
        return true;
    for (auto property : { CSSPropertyFontFamily, CSSPropertyFontFeatureSettings, CSSPropertyFontPalette, CSSPropertyFontSize, CSSPropertyFontSizeAdjust, CSSPropertyFontStyle, CSSPropertyFontVariantAlternates, CSSPropertyFontVariationSettings, CSSPropertyFontWeight, CSSPropertyFontWidth }) {
        if (m_inProgressProperties.get(property))
            return true;
    }
    return false;
}

const ComputedStyle& BuilderState::styleForFontUnits() const
{
    return isResolvingFontProperty() && m_context.parentStyle ? *m_context.parentStyle : m_style;
}

float BuilderState::zoomWithTextZoomFactor()
{
    if (auto* environment = document().styleEnvironment()) {
        float textZoomFactor = style().textZoom() != TextZoom::Reset ? environment->textZoomFactor() : 1.0f;
        float usedZoom = evaluationTimeZoomEnabled(*this) ? 1.0f : style().usedZoom();
        return usedZoom * textZoomFactor;
    }
    return cssToLengthConversionData().zoom();
}

// SVG handles zooming in a different way compared to CSS. The whole document is scaled instead
// of each individual length value in the render style / tree. CSSPrimitiveValue::resolveAsLength*()
// multiplies each resolved length with the zoom multiplier - so for SVG we need to disable that.
// Though all CSS values that can be applied to outermost <svg> elements (width/height/border/padding...)
// need to respect the scaling. RenderBox (the parent class of LegacyRenderSVGRoot) grabs values like
// width/height/border/padding/... from the ComputedStyle -> for SVG these values would never scale,
// if we'd pass a 1.0 zoom factor everywhere. So we only pass a zoom factor of 1.0 for specific
// properties that are NOT allowed to scale within a zoomed SVG document (letter/word-spacing/font-size).
bool BuilderState::useSVGZoomRules() const
{
    return is<SVGElement>(element());
}

bool BuilderState::useSVGZoomRulesForLength() const
{
    return is<SVGElement>(element()) && !(is<SVGSVGElement>(*element()) && element()->parentNode());
}

RefPtr<Image> BuilderState::createStyleImage(const CSSValue& value) const
{
    if (auto* imageValue = dynamicDowncast<CSSImageValue>(value))
        return Style::createStyleImage(*imageValue, *this);
    if (auto* imageSetValue = dynamicDowncast<CSSImageSetValue>(value))
        return Style::createStyleImage(*imageSetValue, *this);
    if (auto* imageValue = dynamicDowncast<CSSCursorImageValue>(value))
        return Style::createStyleImage(*imageValue, *this);
    if (auto* imageValue = dynamicDowncast<CSSNamedImageValue>(value))
        return Style::createStyleImage(*imageValue, *this);
    if (auto* crossfadeValue = dynamicDowncast<CSSCrossfadeValue>(value))
        return Style::createStyleImage(*crossfadeValue, *this);
    if (auto* filterImageValue = dynamicDowncast<CSSFilterImageValue>(value))
        return Style::createStyleImage(*filterImageValue, *this);
    if (auto* gradientValue = dynamicDowncast<CSSGradientValue>(value))
        return Style::createStyleImage(*gradientValue, *this);
    if (auto* colorImageValue = dynamicDowncast<CSSColorImageValue>(value))
        return Style::createStyleImage(*colorImageValue, *this);
    if (auto* lightDarkImageValue = dynamicDowncast<CSSLightDarkImageValue>(value))
        return Style::createStyleImage(*lightDarkImageValue, *this);
    if (auto* paintImageValue = dynamicDowncast<CSSPaintImageValue>(value))
        return Style::createStyleImage(*paintImageValue, *this);
    return nullptr;
}

void BuilderState::registerSubstitutionAttribute(const AtomString& attributeLocalName, const Scope* targetScope)
{
    m_registeredSubstitutionAttributes.append({ attributeLocalName, targetScope });
}

void BuilderState::adjustStyleForInterCharacterRuby()
{
    if (!m_style.isInterCharacterRubyPosition() || !element() || !element()->hasTagName(HTMLNames::rtTag))
        return;

    m_style.setTextAlign(TextAlign::Center);
    if (!m_style.writingMode().isVerticalTypographic())
        m_style.setWritingMode(StyleWritingMode::VerticalLr);
}

void BuilderState::updateFont()
{
    Ref fontSelector = *const_cast<Document&>(document()).fontSelector();

    auto needsUpdate = [&] {
        return m_fontDirty || !m_style.fontCascade().fonts();
    };

    if (!needsUpdate())
        return;

#if ENABLE(TEXT_AUTOSIZING)
    updateFontForTextSizeAdjust();
#endif
    updateFontForGenericFamilyChange();
    updateFontForZoomChange();
    updateFontForOrientationChange();
    updateFontForSizeChange();

    m_style.fontCascade().update(fontSelector.ptr());

    m_fontDirty = false;
}

#if ENABLE(TEXT_AUTOSIZING)
void BuilderState::updateFontForTextSizeAdjust()
{
    if (m_style.textSizeAdjust().isAuto()
        || !document().settings().textAutosizingEnabled()
        || (document().settings().textAutosizingUsesIdempotentMode()
            && !m_style.textSizeAdjust().isNone()
            && !document().settings().idempotentModeAutosizingOnlyHonorsPercentages()))
        return;

    auto newFontDescription = m_style.fontDescription();
    auto baseSize = newFontDescription.specifiedSize();
    if (!m_style.textSizeAdjust().isNone())
        baseSize *= m_style.textSizeAdjust().multiplier();

    float zoomFactor = m_style.usedZoom();
    if (auto* environment = document().styleEnvironment(); environment && m_style.textZoom() != TextZoom::Reset)
        zoomFactor *= environment->textZoomFactor();
    newFontDescription.setComputedSize(baseSize * zoomFactor, zoomFactor);

    m_style.setFontDescriptionWithoutUpdate(WTF::move(newFontDescription));
}
#endif

void BuilderState::updateFontForZoomChange()
{
    if (m_style.usedZoom() == parentStyle().usedZoom() && m_style.textZoom() == parentStyle().textZoom())
        return;

#if ENABLE(TEXT_AUTOSIZING)
    // When text-size-adjust has an active percentage, updateFontForTextSizeAdjust() has already
    // computed the correct size (incorporating both the multiplier and the current zoom factor).
    // Skip recalculation here to avoid overwriting that result, which would lose the
    // text-size-adjust multiplier.
    if (document().settings().textAutosizingEnabled()
        && !m_style.textSizeAdjust().isAuto()
        && !m_style.textSizeAdjust().isNone()
        && (!document().settings().textAutosizingUsesIdempotentMode()
            || document().settings().idempotentModeAutosizingOnlyHonorsPercentages()))
        return;
#endif

    setFontDescriptionFontSize(m_style.fontDescription().specifiedSize());
}

void BuilderState::updateFontForGenericFamilyChange()
{
    const auto& childFont = m_style.fontDescription();

    if (childFont.isAbsoluteSize())
        return;

    const auto& parentFont = parentStyle().fontDescription();
    if (childFont.useFixedDefaultSize() == parentFont.useFixedDefaultSize())
        return;

    // We know the parent is monospace or the child is monospace, and that font
    // size was unspecified. We want to scale our font size as appropriate.
    // If the font uses a keyword size, then we refetch from the table rather than
    // multiplying by our scale factor.
    float size = [&] {
        if (CSSValueID sizeIdentifier = keywordSizeAsIdentifier(childFont))
            return Style::fontSizeForKeyword(sizeIdentifier, childFont.useFixedDefaultSize(), document());

        auto fixedSize =  document().settings().defaultFixedFontSize();
        auto defaultSize =  document().settings().defaultFontSize();
        float fixedScaleFactor = (fixedSize && defaultSize) ? static_cast<float>(fixedSize) / defaultSize : 1;
        return parentFont.useFixedDefaultSize() ? childFont.specifiedSize() / fixedScaleFactor : childFont.specifiedSize() * fixedScaleFactor;
    }();

    auto newFontDescription = childFont;
    setFontSize(newFontDescription, size);
    m_style.setFontDescriptionWithoutUpdate(WTF::move(newFontDescription));
}

void BuilderState::updateFontForOrientationChange()
{
    auto [fontOrientation, glyphOrientation] = m_style.fontAndGlyphOrientation();

    const auto& fontDescription = m_style.fontDescription();
    if (fontDescription.orientation() == fontOrientation && fontDescription.nonCJKGlyphOrientation() == glyphOrientation)
        return;

    auto newFontDescription = fontDescription;
    newFontDescription.setNonCJKGlyphOrientation(glyphOrientation);
    newFontDescription.setOrientation(fontOrientation);
    m_style.setFontDescriptionWithoutUpdate(WTF::move(newFontDescription));
}

void BuilderState::updateFontForSizeChange()
{
    m_style.synchronizeLetterSpacingWithFontCascadeWithoutUpdate();
    m_style.synchronizeWordSpacingWithFontCascadeWithoutUpdate();
}

void BuilderState::setFontSize(FontCascadeDescription& fontDescription, float size)
{
    fontDescription.setSpecifiedSize(size);
    auto computedFontSize = Style::computedFontSizeFromSpecifiedSize(size, fontDescription.isAbsoluteSize(), useSVGZoomRules(), style(), document());
    fontDescription.setComputedSize(computedFontSize.size, computedFontSize.usedZoomFactor);
}

CSSPropertyID BuilderState::cssPropertyID() const
{
    return m_currentProperty ? m_currentProperty->id : CSSPropertyInvalid;
}

bool BuilderState::isCurrentPropertyInvalidAtComputedValueTime() const
{
    return m_invalidAtComputedValueTimeProperties.get(cssPropertyID());
}

void BuilderState::setCurrentPropertyInvalidAtComputedValueTime()
{
    m_invalidAtComputedValueTimeProperties.set(cssPropertyID());
}

void BuilderState::setUsesViewportUnits()
{
    m_style.setUsesViewportUnits();
}

void BuilderState::setIsContainerDependent()
{
    m_style.setIsContainerDependent();
}

double BuilderState::lookupCSSRandomBaseValue(const CSSCalc::RandomCachingKey& key, std::optional<CSS::Keyword::ElementScoped> elementScoped) const
{
    if (elementScoped)
        return protect(element())->lookupCSSRandomBaseValue(style().pseudoElementIdentifier(), key);

    return document().lookupCSSRandomBaseValue(key);
}

// MARK: - Tree Counting Functions

unsigned BuilderState::siblingCount()
{
    // https://drafts.csswg.org/css-values-5/#funcdef-sibling-count

    ASSERT(element());

    // https://drafts.csswg.org/css-shadow-1/#tree-scoped-name-loosely-matched
    // "loosely-matched tree-scoped references" return 0 for cross-tree styling.
    if (m_currentProperty && m_currentProperty->styleScopeOrdinal <= ScopeOrdinal::ContainingHost)
        return 0;

    // The children of a shadow root are siblings too, but only an element can record that its children count each other.
    if (!element()->parentNode())
        return 1;

    m_style.setUsesTreeCountingFunctions();
    if (auto* parent = element()->parentElement()) {
        parent->setChildrenAffectedByBackwardPositionalRules();
        parent->setChildrenAffectedByForwardPositionalRules();
    }

    unsigned count = 1;
    for (const auto* sibling = ElementTraversal::previousSibling(*element()); sibling; sibling = ElementTraversal::previousSibling(*sibling))
        ++count;
    for (const auto* sibling = ElementTraversal::nextSibling(*element()); sibling; sibling = ElementTraversal::nextSibling(*sibling))
        ++count;
    return count;
}

unsigned BuilderState::siblingIndex()
{
    // https://drafts.csswg.org/css-values-5/#funcdef-sibling-index

    ASSERT(element());

    // https://drafts.csswg.org/css-shadow-1/#tree-scoped-name-loosely-matched
    // "loosely-matched tree-scoped references" return 0 for cross-tree styling.
    if (m_currentProperty && m_currentProperty->styleScopeOrdinal <= ScopeOrdinal::ContainingHost)
        return 0;

    // The children of a shadow root are siblings too, but only an element can record that its children count each other.
    if (!element()->parentNode())
        return 1;

    m_style.setUsesTreeCountingFunctions();
    if (auto* parent = element()->parentElement()) {
        parent->setChildrenAffectedByBackwardPositionalRules();
        parent->setChildrenAffectedByForwardPositionalRules();
    }

    unsigned count = 1;
    for (const auto* sibling = ElementTraversal::previousSibling(*element()); sibling; sibling = ElementTraversal::previousSibling(*sibling))
        ++count;
    return count;
}

void BuilderState::disableNativeAppearanceIfNeeded(CSSPropertyID propertyID, PropertyCascade::Origin origin)
{
    auto shouldDisable = [&] {
        if (origin != PropertyCascade::Origin::Author)
            return false;
        if (!CSSProperty::disablesNativeAppearance(propertyID))
            return false;
        if (!applyPropertyToRegularStyle())
            return false;
        SUPPRESS_UNCOUNTED_ARG return element()->isDevolvableWidget() || defaultStyleTheme().hasAppearanceForElementTypeFromUAStyle(*element());
    };

    if (shouldDisable())
        style().setNativeAppearanceDisabled(true);
}


} // namespace Style
} // namespace WebCore
