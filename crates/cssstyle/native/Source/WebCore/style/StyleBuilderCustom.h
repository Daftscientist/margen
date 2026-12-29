/*
 * Copyright (C) 2013-2014 Google Inc. All rights reserved.
 * Copyright (C) 2014-2022 Apple Inc. All rights reserved.
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "AnchorPositionEvaluator.h"
#include "CSSCounterStyleRegistry.h"
#include "CSSCounterStyleRule.h"
#include "CSSPropertyParserConsumer+Font.h"
#include "CSSRegisteredCustomProperty.h"
#include "CSSStringValue.h"
#include "CSSValueList.h"
#include "CSSValuePair.h"
#include "CSSValuePool.h"
#include "DocumentQuirks.h"
#include "ElementAncestorIteratorInlines.h"
#include "FontCascadeInlines.h"
#include "FontKeywordSizeInlines.h"
#include "FontSelectionValueInlines.h"
#include "HTMLElement.h"
#include "OpenTypeMathData.h"
#include "PseudoElementIdentifier.h"
#include "SVGElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGPathElement.h"
#include "Settings.h"
#include "StyleBuilderChecking.h"
#include "StyleBuilderStateInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleFontSizeFunctions.h"
#include "StyleKeyword+CSSValueConversion.h"
#include "StylePrimitiveNumericOrKeyword+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StyleResolveForFont.h"
#include "StyleResolver.h"
#include "StyleTextEdge+CSSValueConversion.h"
#include "StyleValueTypes+CSSValueConversion.h"
#include "TextSpacing.h"
#include <ranges>

#include "StyleEnvironment.h"

namespace WebCore {
namespace Style {

template<typename T>
decltype(auto) forwardInheritedValue(T&& value)
{
    if constexpr (std::is_lvalue_reference_v<T>)
        return std::remove_cvref_t<T>(value);
    else
        return std::forward<T>(value);
}

class BuilderCustom {
public:
    static void applyInheritFontFamily(BuilderState&);
    static void applyInitialFontFamily(BuilderState&);
    static void applyValueFontFamily(BuilderState&, CSSValue&);

    static void applyInheritFontSize(BuilderState&);
    static void applyInitialFontSize(BuilderState&);
    static void applyValueFontSize(BuilderState&, CSSValue&);

    static void applyInheritLetterSpacing(BuilderState&);
    static void applyInitialLetterSpacing(BuilderState&);
    static void applyValueLetterSpacing(BuilderState&, CSSValue&);

#if ENABLE(TEXT_AUTOSIZING)
    static void applyInheritLineHeight(BuilderState&);
    static void applyInitialLineHeight(BuilderState&);
    static void applyValueLineHeight(BuilderState&, CSSValue&);
#endif

    static void applyInheritWordSpacing(BuilderState&);
    static void applyInitialWordSpacing(BuilderState&);
    static void applyValueWordSpacing(BuilderState&, CSSValue&);

    static void applyInheritZoom(BuilderState&);
    static void applyInitialZoom(BuilderState&);
    static void applyValueZoom(BuilderState&, CSSValue&);

    // Custom handling of initial setting only.
    static void applyInitialBorderTopWidth(BuilderState&);
    static void applyInitialBorderRightWidth(BuilderState&);
    static void applyInitialBorderBottomWidth(BuilderState&);
    static void applyInitialBorderLeftWidth(BuilderState&);
    static void applyInitialOutlineWidth(BuilderState&);
    static void applyInitialColumnRuleWidth(BuilderState&);
    static void applyInitialRowRuleWidth(BuilderState&);
    static void applyInitialColor(BuilderState&);

    // Custom handling of value setting only.
    static void applyValueColor(BuilderState&, CSSValue&);
    static void applyValueWebkitLocale(BuilderState&, CSSValue&);
    static void applyValueTextOrientation(BuilderState&, CSSValue&);
#if ENABLE(TEXT_AUTOSIZING)
    static void applyValueWebkitTextSizeAdjust(BuilderState&, CSSValue&);
#endif
    static void applyValueWebkitTextZoom(BuilderState&, CSSValue&);
    static void applyValueWritingMode(BuilderState&, CSSValue&);
    static void applyValueFontSizeAdjust(BuilderState&, CSSValue&);
    static void applyValueHyphenateLimitChars(BuilderState&, CSSValue&);
    static void applyValueMaxLines(BuilderState&, CSSValue&);
    static void applyValueOutlineColor(BuilderState&, CSSValue&);
    static void applyValueScrollMarkerGroup(BuilderState&, CSSValue&);
    static void applyValueTextFit(BuilderState&, CSSValue&);
    static void applyValueWordSpaceTransform(BuilderState&, CSSValue&);

    // An intrinsic auto repetition computes to none outside grid lanes containers (see gridTemplateListForDisplay).
    static void applyInheritGridTemplateColumns(BuilderState&);
    static void applyValueGridTemplateColumns(BuilderState&, CSSValue&);
    static void applyInheritGridTemplateRows(BuilderState&);
    static void applyValueGridTemplateRows(BuilderState&, CSSValue&);

private:
    static GridTemplateList gridTemplateListForDisplay(const BuilderState&, GridTemplateList&&);

    static void resetUsedZoom(BuilderState&);

    static float largerFontSize(float size);
    static float smallerFontSize(float size);
    static float determineRubyTextSizeMultiplier(BuilderState&);
    static float determineMathDepthScale(BuilderState&);
};

// MARK: - CoordinatedValueList Utilities

template<auto propertyID, auto listMutableGetter, typename ListType>
void applyInitialCoordinatedValueListProperty(BuilderState& builderState)
{
    using PropertyAccessor = CoordinatedValueListPropertyAccessor<propertyID>;

    auto& list = (builderState.style().*listMutableGetter)();
    ASSERT(list.computedLength() > 0);

    PropertyAccessor { list[0] }.set(PropertyAccessor::initial());

    for (size_t i = 0; i < list.computedLength(); ++i)
        PropertyAccessor { list[i] }.clear();
}

template<auto propertyID, auto listMutableGetter, auto listGetter, typename ListType>
void applyInheritCoordinatedValueListProperty(BuilderState& builderState)
{
    using PropertyAccessor = CoordinatedValueListPropertyAccessor<propertyID>;
    using ConstPropertyAccessor = CoordinatedValueListPropertyConstAccessor<propertyID>;

    auto& list = (builderState.style().*listMutableGetter)();
    auto& parentList = (builderState.parentStyle().*listGetter)();

    size_t i = 0;
    size_t parentSize = parentList.isInitial() ? 0 : parentList.computedLength();

    for (; i < parentSize && ConstPropertyAccessor { parentList[i] }.isSet(); ++i) {
        if (list.computedLength() <= i)
            list.append(typename ListType::value_type { });
        PropertyAccessor { list[i] }.set(forwardInheritedValue(ConstPropertyAccessor { parentList[i] }.get()));
    }

    for (; i < list.computedLength(); ++i)
        PropertyAccessor { list[i] }.clear();
}

template<auto propertyID, auto listMutableGetter, typename ItemType, typename ListType>
void applyValueCoordinatedValueListProperty(BuilderState& builderState, CSSValue& value)
{
    using PropertyAccessor = CoordinatedValueListPropertyAccessor<propertyID>;

    auto& list = (builderState.style().*listMutableGetter)();

    auto set = [&](auto i, auto& item) {
        if (isValueID(item, CSSValueInitial))
            PropertyAccessor { list[i] }.set(PropertyAccessor::initial());
        else
            PropertyAccessor { list[i] }.set(toStyleFromCSSValue<ItemType>(builderState, item));
    };

    size_t i = 0;
    if (RefPtr valueList = dynamicDowncast<CSSValueList>(value)) {
        for (Ref item : *valueList) {
            if (i >= list.computedLength())
                list.append(typename ListType::value_type { });

            set(i, item.get());
            ++i;
        }
    } else {
        ASSERT(list.computedLength() > 0);
        set(0, value);
        i = 1;
    }

    for (; i < list.computedLength(); ++i)
        PropertyAccessor { list[i] }.clear();
}

// MARK: - Custom conversions

inline void BuilderCustom::resetUsedZoom(BuilderState& builderState)
{
    // Reset the zoom in effect. This allows the setZoom method to accurately compute a new zoom in effect.
    builderState.setUsedZoom(builderState.parentStyle().usedZoom());
}

inline void BuilderCustom::applyInitialZoom(BuilderState& builderState)
{
    resetUsedZoom(builderState);
    builderState.setZoom(ComputedStyle::initialZoom());
}

inline void BuilderCustom::applyInheritZoom(BuilderState& builderState)
{
    resetUsedZoom(builderState);
    builderState.setZoom(forwardInheritedValue(builderState.parentStyle().zoom()));
}

inline void BuilderCustom::applyValueZoom(BuilderState& builderState, CSSValue& value)
{
    if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (keywordValue->valueID()) {
        case CSSValueNormal:
            resetUsedZoom(builderState);
            builderState.setZoom(Style::ComputedStyle::initialZoom());
            return;

        default:
            builderState.setCurrentPropertyInvalidAtComputedValueTime();
            return;
        }
    }

    resetUsedZoom(builderState);
    auto zoom = toStyleFromCSSValue<Zoom>(builderState, value);
    builderState.setZoom(isZero(zoom) ? Zoom { 1.0f } : zoom);
}

void maybeUpdateFontForLetterSpacingOrWordSpacing(BuilderState& builderState, CSSValue& value)
{
    // This is unfortunate. It's related to https://github.com/w3c/csswg-drafts/issues/5498.
    //
    // From StyleBuilder's point of view, there's a dependency cycle:
    // letter-spacing accepts an arbitrary <length>, which must be resolved against a font, which must
    // be selected after all the properties that affect font selection are processed, but letter-spacing
    // itself affects font selection because it can disable font features. StyleBuilder has some (valid)
    // ASSERT()s which would fire because of this cycle.
    //
    // There isn't *actually* a dependency cycle, though, as none of the font-relative units are
    // actually sensitive to font features (luckily). The problem is that our StyleBuilder is only
    // smart enough to consider fonts as one indivisible thing, rather than having the deeper
    // understanding that different parts of fonts may or may not depend on each other.
    //
    // So, we update the font early here, so that if there is a font-relative unit inside the CSSValue,
    // its font is updated and ready to go. In the worst case there might be a second call to
    // updateFont() later, but that isn't bad for perf because 1. It only happens twice if there is
    // actually a font-relative unit passed to letter-spacing or word-spacing, and 2. updateFont() internally
    // has logic to only do work if the font is actually dirty.

    if (auto* primitiveValue = dynamicDowncast<CSSPrimitiveValue>(value)) {
        if (primitiveValue->isFontRelativeLength() || primitiveValue->isCalculated())
            builderState.updateFont();
    }
}

inline void BuilderCustom::applyInheritWordSpacing(BuilderState& builderState)
{
    builderState.style().setWordSpacing(forwardInheritedValue(builderState.parentStyle().computedWordSpacing()));
    builderState.setFontDirty();
}

inline void BuilderCustom::applyInitialWordSpacing(BuilderState& builderState)
{
    builderState.style().setWordSpacing(ComputedStyle::initialWordSpacing());
    builderState.setFontDirty();
}

void BuilderCustom::applyValueWordSpacing(BuilderState& builderState, CSSValue& value)
{
    maybeUpdateFontForLetterSpacingOrWordSpacing(builderState, value);
    builderState.style().setWordSpacing(toStyleFromCSSValue<WordSpacing>(builderState, value));
    builderState.setFontDirty();
}

inline void BuilderCustom::applyInheritLetterSpacing(BuilderState& builderState)
{
    builderState.style().setLetterSpacing(forwardInheritedValue(builderState.parentStyle().computedLetterSpacing()));
    builderState.setFontDirty();
}

inline void BuilderCustom::applyInitialLetterSpacing(BuilderState& builderState)
{
    builderState.style().setLetterSpacing(ComputedStyle::initialLetterSpacing());
    builderState.setFontDirty();
}

inline void BuilderCustom::applyValueLetterSpacing(BuilderState& builderState, CSSValue& value)
{
    maybeUpdateFontForLetterSpacingOrWordSpacing(builderState, value);
    builderState.style().setLetterSpacing(toStyleFromCSSValue<LetterSpacing>(builderState, value));
    builderState.setFontDirty();
}

#if ENABLE(TEXT_AUTOSIZING)

inline void BuilderCustom::applyInheritLineHeight(BuilderState& builderState)
{
    builderState.style().setLineHeight(forwardInheritedValue(builderState.parentStyle().lineHeight()));
    builderState.style().setSpecifiedLineHeight(forwardInheritedValue(builderState.parentStyle().specifiedLineHeight()));
}

inline void BuilderCustom::applyInitialLineHeight(BuilderState& builderState)
{
    builderState.style().setLineHeight(ComputedStyle::initialLineHeight());
    builderState.style().setSpecifiedLineHeight(ComputedStyle::initialSpecifiedLineHeight());
}

static inline float computeBaseSpecifiedFontSize(const Document& document, const ComputedStyle& style, bool percentageAutosizingEnabled)
{
    float result = style.specifiedFontSize();
    auto* environment = document.styleEnvironment();
    if (environment && style.textZoom() != TextZoom::Reset)
        result *= environment->textZoomFactor();
    result *= style.usedZoom();
    if (percentageAutosizingEnabled
        && (!document.settings().textAutosizingUsesIdempotentMode() || document.settings().idempotentModeAutosizingOnlyHonorsPercentages()))
        result *= style.textSizeAdjust().multiplier();
    return result;
}

static inline float computeLineHeightMultiplierDueToFontSize(const Document& document, const ComputedStyle& style, const CSSValue& value)
{
    bool percentageAutosizingEnabled = document.settings().textAutosizingEnabled() && style.textSizeAdjust().isPercentage();

    if (RefPtr primitiveValue = dynamicDowncast<CSSPrimitiveValue>(value); primitiveValue && primitiveValue->isLength()) {
        auto minimumFontSize = document.settings().minimumFontSize();
        if (minimumFontSize > 0) {
            auto specifiedFontSize = computeBaseSpecifiedFontSize(document, style, percentageAutosizingEnabled);
            // Small font sizes cause a preposterously large (near infinity) line-height. Add a fuzz-factor of 1px which opts out of
            // boosted line-height.
            if (specifiedFontSize < minimumFontSize && specifiedFontSize >= 1) {
                // FIXME: There are two settings which are relevant here: minimum font size, and minimum logical font size (as
                // well as things like the zoom property, text zoom on the page, and text autosizing). The minimum logical font
                // size is nonzero by default, and already incorporated into the computed font size, so if we just use the ratio
                // of the computed : specified font size, it will be > 1 in the cases where the minimum logical font size kicks
                // in. In general, this is the right thing to do, however, this kind of blanket change is too risky to perform
                // right now. https://bugs.webkit.org/show_bug.cgi?id=174570 tracks turning this on. For now, we can just pretend
                // that the minimum font size is the only thing affecting the computed font size.

                // This calculation matches the line-height computed size calculation in
                // TextAutoSizing::Value::adjustTextNodeSizes().
                auto scaleChange = minimumFontSize / specifiedFontSize;
                return scaleChange;
            }
        }
    }

    if (percentageAutosizingEnabled && !document.settings().textAutosizingUsesIdempotentMode())
        return style.textSizeAdjust().multiplier();
    return 1;
}

inline void BuilderCustom::applyValueLineHeight(BuilderState& builderState, CSSValue& value)
{
    if (CSSPropertyParserHelpers::isSystemFontShorthand(valueID(value))) {
        applyInitialLineHeight(builderState);
        return;
    }

    auto lineHeight = toStyleFromCSSValue<LineHeight>(builderState, value, 1.0f);

    auto computedLineHeight = [&] -> LineHeight {
        if (lineHeight.isNormal())
            return lineHeight;

        auto multiplier = computeLineHeightMultiplierDueToFontSize(builderState.document(), builderState.style(), value);
        if (multiplier == 1)
            return lineHeight;

        return toStyleFromCSSValue<LineHeight>(builderState, value, multiplier);
    }();

    builderState.style().setLineHeight(WTF::move(computedLineHeight));
    builderState.style().setSpecifiedLineHeight(WTF::move(lineHeight));
}

#endif

inline void BuilderCustom::applyValueWebkitLocale(BuilderState& builderState, CSSValue& value)
{
    builderState.setFontDescriptionSpecifiedLocale(toStyleFromCSSValue<WebkitLocale>(builderState, value));
}

inline void BuilderCustom::applyValueWritingMode(BuilderState& builderState, CSSValue& value)
{
    builderState.setWritingMode(fromCSSValue<StyleWritingMode>(value));
    builderState.style().setHasExplicitlySetWritingMode(true);
}

inline void BuilderCustom::applyValueTextOrientation(BuilderState& builderState, CSSValue& value)
{
    builderState.setTextOrientation(fromCSSValue<TextOrientation>(value));
}

// grid-template-columns and grid-template-rows

// CSS Grid 3 lets repeat(auto-fill) and repeat(auto-fit) take intrinsic track sizes (min-content, max-content, auto,
// fit-content(), and minmax() of those), and says how many repetitions they make in a grid lanes container only
// (https://drafts.csswg.org/css-grid-3/#repeat-notation). Regular grid layout counts repetitions from fixed sizes alone,
// so on every other element such a track list computes to none, as the web-platform-tests expect of an element that is
// not a grid lanes container. The display used here is the one already applied: display is a high-priority property.
inline GridTemplateList BuilderCustom::gridTemplateListForDisplay(const BuilderState& builderState, GridTemplateList&& list)
{
    auto isFixedBreadth = [](const GridTrackBreadth& breadth) {
        return breadth.isLength() && !breadth.isContentSized();
    };
    auto isIntrinsic = [&](const GridTrackSize& size) {
        return size.isFitContent() || (!isFixedBreadth(size.minTrackBreadth()) && !isFixedBreadth(size.maxTrackBreadth()));
    };

    if (builderState.style().display().isGridLanesBox() || !std::ranges::any_of(list.autoRepeatSizes, isIntrinsic))
        return WTF::move(list);
    return CSS::Keyword::None { };
}

inline void BuilderCustom::applyInheritGridTemplateColumns(BuilderState& builderState)
{
    builderState.style().setGridTemplateColumns(gridTemplateListForDisplay(builderState, forwardInheritedValue(builderState.parentStyle().gridTemplateColumns())));
}

inline void BuilderCustom::applyValueGridTemplateColumns(BuilderState& builderState, CSSValue& value)
{
    builderState.style().setGridTemplateColumns(gridTemplateListForDisplay(builderState, toStyleFromCSSValue<GridTemplateList>(builderState, value)));
}

inline void BuilderCustom::applyInheritGridTemplateRows(BuilderState& builderState)
{
    builderState.style().setGridTemplateRows(gridTemplateListForDisplay(builderState, forwardInheritedValue(builderState.parentStyle().gridTemplateRows())));
}

inline void BuilderCustom::applyValueGridTemplateRows(BuilderState& builderState, CSSValue& value)
{
    builderState.style().setGridTemplateRows(gridTemplateListForDisplay(builderState, toStyleFromCSSValue<GridTemplateList>(builderState, value)));
}

#if ENABLE(TEXT_AUTOSIZING)
inline void BuilderCustom::applyValueWebkitTextSizeAdjust(BuilderState& builderState, CSSValue& value)
{
    builderState.style().setTextSizeAdjust(toStyleFromCSSValue<TextSizeAdjust>(builderState, value));
    builderState.setFontDirty();
}
#endif

inline void BuilderCustom::applyValueWebkitTextZoom(BuilderState& builderState, CSSValue& value)
{
    builderState.style().setTextZoom(toStyleFromCSSValue<TextZoom>(builderState, value));
    builderState.setFontDirty();
}

// The components of a value made of several in a row: the items of a list, or the value itself, since the parser writes
// a single component without a list.
inline Vector<Ref<const CSSValue>, 3> valueComponents(const CSSValue& value)
{
    Vector<Ref<const CSSValue>, 3> components;
    if (RefPtr list = dynamicDowncast<CSSValueList>(value)) {
        for (Ref item : *list)
            components.append(item);
    } else
        components.append(value);
    return components;
}

inline void BuilderCustom::applyValueHyphenateLimitChars(BuilderState& builderState, CSSValue& value)
{
    // [ auto | <integer [1,∞]> ]{1,3}: a missing second value is auto, a missing third is the second.
    using Value = HyphenateLimitChars::Value;

    auto components = valueComponents(value);
    auto word = toStyleFromCSSValue<Value>(builderState, components[0]);
    auto before = components.size() > 1 ? toStyleFromCSSValue<Value>(builderState, components[1]) : Value { CSS::Keyword::Auto { } };
    auto after = components.size() > 2 ? toStyleFromCSSValue<Value>(builderState, components[2]) : before;
    builderState.style().setHyphenateLimitChars({ word, before, after });
}

inline void BuilderCustom::applyValueMaxLines(BuilderState& builderState, CSSValue& value)
{
    // auto || <integer [1,∞]>
    std::optional<MaximumLines::Count> count;
    bool hasAuto = false;
    for (Ref component : valueComponents(value)) {
        if (valueID(component.get()) == CSSValueAuto)
            hasAuto = true;
        else
            count = toStyleFromCSSValue<MaximumLines::Count>(builderState, component);
    }

    if (!count)
        builderState.style().setMaxLines(CSS::Keyword::Auto { });
    else if (hasAuto)
        builderState.style().setMaxLines({ *count, CSS::Keyword::Auto { } });
    else
        builderState.style().setMaxLines({ *count });
}

inline void BuilderCustom::applyValueOutlineColor(BuilderState& builderState, CSSValue& value)
{
    // auto computes to currentcolor. The spec keeps it as auto where outline-style is auto too; this does not.
    auto color = [&](ForVisitedLink forVisitedLink) {
        if (valueID(value) == CSSValueAuto)
            return Color::currentColor();
        return toStyleFromCSSValue<Color>(builderState, value, forVisitedLink);
    };
    if (builderState.applyPropertyToRegularStyle())
        builderState.style().setOutlineColor(color(ForVisitedLink::No));
    if (builderState.applyPropertyToVisitedLinkStyle())
        builderState.style().setVisitedLinkOutlineColor(color(ForVisitedLink::Yes));
}

inline void BuilderCustom::applyValueScrollMarkerGroup(BuilderState& builderState, CSSValue& value)
{
    // none | [ before | after ] [ links | tabs ]?, where links is the default.
    bool isAfter = false;
    bool isTabs = false;
    for (Ref component : valueComponents(value)) {
        switch (valueID(component.get())) {
        case CSSValueNone:
            builderState.style().setScrollMarkerGroup(ScrollMarkerGroup::None);
            return;
        case CSSValueBefore:
        case CSSValueLinks:
            break;
        case CSSValueAfter:
            isAfter = true;
            break;
        case CSSValueTabs:
            isTabs = true;
            break;
        default:
            builderState.setCurrentPropertyInvalidAtComputedValueTime();
            return;
        }
    }

    if (isAfter)
        builderState.style().setScrollMarkerGroup(isTabs ? ScrollMarkerGroup::AfterTabs : ScrollMarkerGroup::AfterLinks);
    else
        builderState.style().setScrollMarkerGroup(isTabs ? ScrollMarkerGroup::BeforeTabs : ScrollMarkerGroup::BeforeLinks);
}

inline void BuilderCustom::applyValueTextFit(BuilderState& builderState, CSSValue& value)
{
    // none | [ [ grow | shrink ] [ consistent | per-line | per-line-all ]? <percentage [0,∞]>? ]
    auto direction = TextFit::Direction::Grow;
    auto method = TextFit::Method::Consistent;
    std::optional<TextFit::Limit> limit;
    for (Ref component : valueComponents(value)) {
        switch (valueID(component.get())) {
        case CSSValueNone:
            builderState.style().setTextFit(CSS::Keyword::None { });
            return;
        case CSSValueGrow:
            direction = TextFit::Direction::Grow;
            break;
        case CSSValueShrink:
            direction = TextFit::Direction::Shrink;
            break;
        case CSSValueConsistent:
            method = TextFit::Method::Consistent;
            break;
        case CSSValuePerLine:
            method = TextFit::Method::PerLine;
            break;
        case CSSValuePerLineAll:
            method = TextFit::Method::PerLineAll;
            break;
        default:
            limit = toStyleFromCSSValue<TextFit::Limit>(builderState, component);
            break;
        }
    }
    builderState.style().setTextFit({ direction, method, limit });
}

inline void BuilderCustom::applyValueWordSpaceTransform(BuilderState& builderState, CSSValue& value)
{
    // none | [ space | ideographic-space ] && auto-phrase?
    bool isIdeographic = false;
    bool hasAutoPhrase = false;
    for (Ref component : valueComponents(value)) {
        switch (valueID(component.get())) {
        case CSSValueNone:
            builderState.style().setWordSpaceTransform(WordSpaceTransform::None);
            return;
        case CSSValueSpace:
            break;
        case CSSValueIdeographicSpace:
            isIdeographic = true;
            break;
        case CSSValueAutoPhrase:
            hasAutoPhrase = true;
            break;
        default:
            builderState.setCurrentPropertyInvalidAtComputedValueTime();
            return;
        }
    }

    if (isIdeographic)
        builderState.style().setWordSpaceTransform(hasAutoPhrase ? WordSpaceTransform::IdeographicSpaceAutoPhrase : WordSpaceTransform::IdeographicSpace);
    else
        builderState.style().setWordSpaceTransform(hasAutoPhrase ? WordSpaceTransform::SpaceAutoPhrase : WordSpaceTransform::Space);
}

inline void BuilderCustom::applyInitialFontFamily(BuilderState& builderState)
{
    auto& fontDescription = builderState.fontDescription();
    auto initialDesc = FontCascadeDescription();

    // We need to adjust the size to account for the generic family change from monospace to non-monospace.
    if (fontDescription.useFixedDefaultSize()) {
        if (CSSValueID sizeIdentifier = keywordSizeAsIdentifier(fontDescription))
            builderState.setFontDescriptionFontSize(fontSizeForKeyword(sizeIdentifier, false, builderState.document()));
    }

    if (!initialDesc.firstFamily().name.isEmpty())
        builderState.setFontDescriptionFamilies(FontFamilies { initialDesc.families(), fontDescription.hasAuthorSpecifiedNonGenericPrimaryFont() });
}

inline void BuilderCustom::applyInheritFontFamily(BuilderState& builderState)
{
    builderState.setFontDescriptionFamilies(forwardInheritedValue(builderState.parentStyle().fontFamily()));
}

inline void BuilderCustom::applyValueFontFamily(BuilderState& builderState, CSSValue& value)
{
    auto& fontDescription = builderState.fontDescription();

    // Before mapping in a new font-family property, we should reset the generic family.
    bool oldFamilyUsedFixedDefaultSize = fontDescription.useFixedDefaultSize();

    builderState.setFontDescriptionFamilies(toStyleFromCSSValue<FontFamilies>(builderState, value));

    if (fontDescription.useFixedDefaultSize() != oldFamilyUsedFixedDefaultSize) {
        if (CSSValueID sizeIdentifier = keywordSizeAsIdentifier(fontDescription))
            builderState.setFontDescriptionFontSize(fontSizeForKeyword(sizeIdentifier, !oldFamilyUsedFixedDefaultSize, builderState.document()));
    }
}

inline void BuilderCustom::applyInitialBorderTopWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setBorderTopWidth(LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()));
    else
        builderState.style().setBorderTopWidth(ComputedStyle::initialBorderTopWidth());
}

inline void BuilderCustom::applyInitialBorderRightWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setBorderRightWidth(LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()));
    else
        builderState.style().setBorderRightWidth(ComputedStyle::initialBorderRightWidth());
}

inline void BuilderCustom::applyInitialBorderBottomWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setBorderBottomWidth(LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()));
    else
        builderState.style().setBorderBottomWidth(ComputedStyle::initialBorderBottomWidth());
}

inline void BuilderCustom::applyInitialBorderLeftWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setBorderLeftWidth(LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()));
    else
        builderState.style().setBorderLeftWidth(ComputedStyle::initialBorderLeftWidth());
}

inline void BuilderCustom::applyInitialOutlineWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setOutlineWidth(LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()));
    else
        builderState.style().setOutlineWidth(ComputedStyle::initialOutlineWidth());
}

inline void BuilderCustom::applyInitialColumnRuleWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setColumnRuleWidth(LineWidth { LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()) });
    else
        builderState.style().setColumnRuleWidth(ComputedStyle::initialColumnRuleWidth());
}

inline void BuilderCustom::applyInitialRowRuleWidth(BuilderState& builderState)
{
    if (!builderState.cssToLengthConversionData().evaluationTimeZoomEnabled())
        builderState.style().setRowRuleWidth(LineWidth { LineWidth::snapLengthAsBorderWidth(3.0f * builderState.style().usedZoom(), builderState.style().deviceScaleFactor()) });
    else
        builderState.style().setRowRuleWidth(ComputedStyle::initialRowRuleWidth());
}

inline void BuilderCustom::applyInitialFontSize(BuilderState& builderState)
{
    auto fontDescription = builderState.fontDescription();
    float size = fontSizeForKeyword(CSSValueMedium, fontDescription.useFixedDefaultSize(), builderState.document());

    if (size < 0)
        return;

    setKeywordSizeFromIdentifier(fontDescription, CSSValueMedium);
    builderState.setFontSize(fontDescription, size);
    builderState.setFontDescription(WTF::move(fontDescription));
}

inline void BuilderCustom::applyInheritFontSize(BuilderState& builderState)
{
    const auto& parentFontDescription = builderState.parentStyle().fontDescription();
    float size = parentFontDescription.specifiedSize();

    if (size < 0)
        return;

    builderState.setFontDescriptionKeywordSize(parentFontDescription.keywordSize());
    builderState.setFontDescriptionFontSize(size);
}

// When the CSS keyword "larger" is used, this function will attempt to match within the keyword
// table, and failing that, will simply multiply by 1.2.
inline float BuilderCustom::largerFontSize(float size)
{
    // FIXME: Figure out where we fall in the size ranges (xx-small to xxx-large) and scale up to
    // the next size level.
    return size * 1.2f;
}

// Like the previous function, but for the keyword "smaller".
inline float BuilderCustom::smallerFontSize(float size)
{
    // FIXME: Figure out where we fall in the size ranges (xx-small to xxx-large) and scale down to
    // the next size level.
    return size / 1.2f;
}

inline float BuilderCustom::determineRubyTextSizeMultiplier(BuilderState& builderState)
{
    switch (builderState.style().rubyPosition()) {
    case RubyPosition::Over:
    case RubyPosition::Under:
        return 0.5f;

    case RubyPosition::InterCharacter:
        // If the writing mode of the enclosing ruby container is vertical, 'inter-character' value has the same effect as over.
        return !builderState.parentStyle().writingMode().isVerticalTypographic() ? 0.3f : 0.5f;

    case RubyPosition::LegacyInterCharacter:
        // FIXME: This hack is to ensure tone marks are the same size as
        // the bopomofo. This code will go away if we make a special renderer
        // for the tone marks eventually.
        if (auto* element = builderState.element()) {
            for (auto& ancestor : ancestorsOfType<HTMLElement>(*element)) {
                if (ancestor.hasTagName(HTMLNames::rtTag))
                    return 1.0f;
            }
        }
        return 0.25f;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// https://w3c.github.io/mathml-core/#the-math-script-level-property
inline float BuilderCustom::determineMathDepthScale(BuilderState& builderState)
{
    // Step 1.
    auto inherited = builderState.parentStyle().mathDepth();
    auto computed = builderState.style().mathDepth();
    float scale = 1.0f;
    float scaleDown = 0.71f;

    // Step 2.
    if (inherited == computed)
        return scale;
    bool invertScaleFactor = false;
    if (computed < inherited) {
        std::swap(computed, inherited);
        invertScaleFactor = true;
    }

    // Step 3.
    int exponent = computed.value - inherited.value;

    // Step 4.
#if ENABLE(MATHML)
    Ref primaryFont = builderState.style().fontCascade().primaryFont();
    if (RefPtr mathData = primaryFont->mathData()) {
        float scriptPercentScaleDown = mathData->getMathConstant(primaryFont, OpenTypeMathData::MathConstant::ScriptPercentScaleDown);
        if (!scriptPercentScaleDown)
            scriptPercentScaleDown = 0.71;

        float scriptScriptPercentScaleDown = mathData->getMathConstant(primaryFont, OpenTypeMathData::MathConstant::ScriptScriptPercentScaleDown);
        if (!scriptScriptPercentScaleDown)
            scriptScriptPercentScaleDown = 0.5041;

        if (inherited <= 0 && computed >= 2) {
            scale *= scriptScriptPercentScaleDown;
            exponent -= 2;
        } else if (inherited == 1) {
            scale *= scriptScriptPercentScaleDown / scriptPercentScaleDown;
            exponent--;
        } else if (computed == 1) {
            scale *= scriptPercentScaleDown;
            exponent--;
        }
    }
#endif

    // Step 5.
    scale *= std::pow(scaleDown, exponent);

    // Step 6.
    return invertScaleFactor ? 1.f / scale : scale;
}

inline void BuilderCustom::applyValueFontSize(BuilderState& builderState, CSSValue& value)
{
    auto& fontDescription = builderState.fontDescription();
    builderState.setFontDescriptionKeywordSizeFromIdentifier(CSSValueInvalid);

    float parentSize = builderState.parentStyle().fontDescription().specifiedSize();
    bool parentIsAbsoluteSize = builderState.parentStyle().fontDescription().isAbsoluteSize();

    float size = 0;
    if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        auto ident = keywordValue->valueID();
        builderState.setFontDescriptionIsAbsoluteSize((parentIsAbsoluteSize && (ident == CSSValueLarger || ident == CSSValueSmaller || ident == CSSValueWebkitRubyText || ident == CSSValueMath)) || CSSPropertyParserHelpers::isSystemFontShorthand(ident));

        if (CSSPropertyParserHelpers::isSystemFontShorthand(ident))
            size = SystemFontDatabase::singleton().systemFontShorthandSize(CSSPropertyParserHelpers::lowerFontShorthand(ident));

        switch (ident) {
        case CSSValueXxSmall:
        case CSSValueXSmall:
        case CSSValueSmall:
        case CSSValueMedium:
        case CSSValueLarge:
        case CSSValueXLarge:
        case CSSValueXxLarge:
        case CSSValueXxxLarge:
            size = fontSizeForKeyword(ident, fontDescription.useFixedDefaultSize(), builderState.document());
            builderState.setFontDescriptionKeywordSizeFromIdentifier(ident);
            break;
        case CSSValueLarger:
            size = largerFontSize(parentSize);
            break;
        case CSSValueSmaller:
            size = smallerFontSize(parentSize);
            break;
        case CSSValueMath:
            size = determineMathDepthScale(builderState) * parentSize;
            break;
        case CSSValueWebkitRubyText:
            size = determineRubyTextSizeMultiplier(builderState) * parentSize;
            break;
        default:
            break;
        }
    } else if (RefPtr primitiveValue = dynamicDowncast<CSSPrimitiveValue>(value)) {
        // FIXME: Checking `primitiveValue->isPercentageOrParentFontRelativeLength()` is not sufficient to determine if any parent relative length units have been used, as arbitrary calc() expressions may contain them as well. For example, `font-size: calc(1px + 1em)`.
        builderState.setFontDescriptionIsAbsoluteSize(parentIsAbsoluteSize || !primitiveValue->isPercentageOrParentFontRelativeLength());

        auto conversionData = builderState.cssToLengthConversionData().copyForFontSize();

        using StyleType = LengthPercentage<CSS::NonnegativeUnzoomed, float>;

        auto handleLength = [](const auto& length) -> float { return length.resolveZoom(ZoomFactor::none()); };
        auto handlePercentage = [&](const auto& percentage) -> float { return percentage.value * parentSize / 100.0f; };
        auto handleCalc = [&](const auto& calc) -> float { return calc.evaluate(parentSize, ZoomFactor::none()); };

        size =  WTF::switchOn(*primitiveValue,
            [&](const CSSPrimitiveValue::Calc& calc) -> float {
                using CSSRaw = typename StyleType::CSS::Raw;

                auto resolved = toStyle(CSS::UnevaluatedCalc<CSSRaw> { calc }, conversionData);
                return WTF::switchOn(resolved,
                    [&](const typename StyleType::Dimension& length) {
                        return handleLength(length);
                    },
                    [&](const typename StyleType::Percentage& percentage) {
                        return handlePercentage(percentage);
                    },
                    [&](const typename StyleType::Calc& calc) {
                        return handleCalc(calc);
                    }
                );
            },
            [&](const CSSPrimitiveValue::Raw& raw) -> float {
                using CSSDimensionRaw = typename StyleType::Dimension::CSS::Raw;
                using CSSPercentageRaw = typename StyleType::Percentage::CSS::Raw;

                if (auto unit = CSSDimensionRaw::UnitTraits::validate(raw.unit))
                    return handleLength(toStyle(CSSDimensionRaw(*unit, raw.value), conversionData));
                if (auto unit = CSSPercentageRaw::UnitTraits::validate(raw.unit))
                    return handlePercentage(toStyle(CSSPercentageRaw(*unit, raw.value), conversionData));

                builderState.setCurrentPropertyInvalidAtComputedValueTime();
                return 0;
            }
        );
    } else {
        builderState.setCurrentPropertyInvalidAtComputedValueTime();
        return;
    }

    if (size < 0)
        return;

    builderState.setFontDescriptionFontSize(std::min(maximumAllowedFontSize, size));
}

// CanvasText is the initial color according to spec.
// https://www.w3.org/TR/css-color-4/#the-color-property
inline void BuilderCustom::applyInitialColor(BuilderState& builderState)
{
    const CSS::Color initialColor { CSS::KeywordColor { CSSValueCanvastext } };

    if (builderState.applyPropertyToRegularStyle()) {
        auto styleColor = toStyle(initialColor, builderState, ForVisitedLink::No);
        builderState.style().setColor(styleColor.resolveColor(builderState.parentStyle().color()));
    }
    if (builderState.applyPropertyToVisitedLinkStyle()) {
        auto styleColor = toStyle(initialColor, builderState, ForVisitedLink::Yes);
        builderState.style().setVisitedLinkColor(styleColor.resolveColor(builderState.parentStyle().visitedLinkColor()));
    }

    builderState.style().setDisallowsFastPathInheritance();
    builderState.style().setHasExplicitlySetColor(builderState.isAuthorOrigin());
}

// For the color property, "currentcolor" is actually the inherited computed color. In a highlight pseudo-element it is the
// color of the element instead, whatever the highlight of the parent has.
// https://drafts.csswg.org/css-pseudo-4/#highlight-text
inline void BuilderCustom::applyValueColor(BuilderState& builderState, CSSValue& value)
{
    CheckedPtr currentColorStyle = &builderState.parentStyle();
    bool isExplicit = builderState.isAuthorOrigin();
    if (auto identifier = currentColorStyle->pseudoElementIdentifier(); identifier && isHighlightPseudoElement(identifier->type) && builderState.element()) {
        if (auto* elementStyle = builderState.element()->existingComputedStyle())
            currentColorStyle = elementStyle;
        // The highlights below inherit the keyword, so each has the color of its own element.
        if (toStyleFromCSSValue<Color>(builderState, value, ForVisitedLink::No).isCurrentColor())
            isExplicit = false;
    }

    if (builderState.applyPropertyToRegularStyle()) {
        auto color = toStyleFromCSSValue<Color>(builderState, value, ForVisitedLink::No);
        builderState.style().setColor(color.resolveColor(currentColorStyle->color()));
    }
    if (builderState.applyPropertyToVisitedLinkStyle()) {
        auto color = toStyleFromCSSValue<Color>(builderState, value, ForVisitedLink::Yes);
        builderState.style().setVisitedLinkColor(color.resolveColor(currentColorStyle->visitedLinkColor()));
    }

    builderState.style().setDisallowsFastPathInheritance();
    builderState.style().setHasExplicitlySetColor(isExplicit);
}

} // namespace Style
} // namespace WebCore
