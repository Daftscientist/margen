/*
 * Copyright (C) 2000 Lars Knoll (knoll@kde.org)
 *           (C) 2000 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Graham Dennis (graham.dennis@gmail.com)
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
 *
 */

#pragma once

#include "AnimationDataTypes.h"
#include "CompositeOperation.h"
#include "KeyframeInterpolation.h"
#include "StyleComputedStyle.h"
#include "StyleSingleAnimationRangeName.h"
#include "StylePrimitiveNumericTypes.h"
#include <wtf/Vector.h>
#include <wtf/HashSet.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/AtomStringHash.h>

namespace WebCore {

class Element;
class StyleProperties;
class TimingFunction;

namespace Style {
class Resolver;
namespace Interpolation {
class Client;
}
}

// The keyframes of an animation as style resolution produces them: one computed style per keyframe, the properties each
// keyframe sets, and what the set of keyframes uses (viewport or container units, currentcolor, anchor functions and so on).
// Style::Resolver fills them from @keyframes rules; the animation runtime (animation/BlendingKeyframes.h) blends between them.
// This is data and style code only, so style resolution does not need the animation runtime: moved here from
// animation/BlendingKeyframes.{h,cpp}, unchanged except that filling in implicit keyframes takes the facts it needs from the
// owning animation as plain values (ImplicitKeyframesContext) instead of reading the KeyframeEffect.

class BlendingKeyframe final : public KeyframeInterpolation::Keyframe {
public:
    struct Offset {
        Style::SingleAnimationRangeName name;
        Style::Percentage<> value;

        Offset(Style::Percentage<> value)
            : name(Style::SingleAnimationRangeName::Omitted)
            , value(value)
        {
        }

        Offset(CSS::ValueLiteral<CSS::PercentageUnit::Percentage> literal)
            : name(Style::SingleAnimationRangeName::Omitted)
            , value(literal)
        {
        }

        Offset(Style::SingleAnimationRangeName name, Style::Percentage<> value)
            : name(name)
            , value(value)
        {
        }

        Offset(Style::SingleAnimationRangeName name, CSS::ValueLiteral<CSS::PercentageUnit::Percentage> literal)
            : name(name)
            , value(literal)
        {
        }
    };

    BlendingKeyframe(Offset&&, std::unique_ptr<Style::ComputedStyle>&&);
    BlendingKeyframe(const BlendingKeyframe&);

    BlendingKeyframe(BlendingKeyframe&&) = default;
    BlendingKeyframe& operator=(BlendingKeyframe&&) = default;

    // KeyframeInterpolation::Keyframe
    double offset() const final { return m_computedOffset; }
    std::optional<CompositeOperation> compositeOperation() const final { return m_compositeOperation; }
    bool animatesProperty(KeyframeInterpolation::Property) const final;
    bool isBlendingKeyframe() const final { return true; }

    void addProperty(const AnimatableCSSProperty&);
    const HashSet<AnimatableCSSProperty>& properties() const LIFETIME_BOUND { return m_properties; }

    const Offset& specifiedOffset() const LIFETIME_BOUND { return m_specifiedOffset; }
    void setComputedOffset(double offset) { m_computedOffset = offset; }

    bool NODELETE usesRangeOffset() const;

    const Style::ComputedStyle* style() const LIFETIME_BOUND { return m_style.get(); }
    void setStyle(std::unique_ptr<Style::ComputedStyle>&& style) { m_style = WTF::move(style); }

    TimingFunction* timingFunction() const { return m_timingFunction.get(); }
    void setTimingFunction(const RefPtr<TimingFunction>& timingFunction) { m_timingFunction = timingFunction; }

    void setCompositeOperation(std::optional<CompositeOperation> op) { m_compositeOperation = op; }

    bool containsDirectionAwareProperty() const { return m_containsDirectionAwareProperty; }
    void setContainsDirectionAwareProperty(bool containsDirectionAwareProperty) { m_containsDirectionAwareProperty = containsDirectionAwareProperty; }
    bool hasPropertiesWithRevertRuleOrLayer() const { return m_hasPropertiesWithRevertRuleOrLayer; }
    void setHasPropertiesWithRevertRuleOrLayer(bool value) { m_hasPropertiesWithRevertRuleOrLayer = value; }

private:
    Offset m_specifiedOffset;
    double m_computedOffset { std::numeric_limits<double>::quiet_NaN() };
    HashSet<AnimatableCSSProperty> m_properties; // The properties specified in this keyframe.
    std::unique_ptr<Style::ComputedStyle> m_style;
    RefPtr<TimingFunction> m_timingFunction;
    std::optional<CompositeOperation> m_compositeOperation;
    bool m_containsDirectionAwareProperty { false };
    bool m_hasPropertiesWithRevertRuleOrLayer { false };
};

using KeyframesIdentifier = Variant<AtomString, uint64_t>;

namespace Style {

// What filling in the implicit 0% and 100% keyframes needs to know about the animation that owns the keyframes.
struct ImplicitKeyframesContext {
    // The animation's target. Nothing is filled in when it is not connected.
    Element& target;
    // The animation as an interpolation client, used to blend the underlying style into an existing 0% or 100% keyframe.
    const Interpolation::Client& interpolationClient;
    // CSS Animations default to 'replace' compositing for the keyframes added here, and share an animation-wide timing function.
    bool isCSSAnimation { false };
    // For a CSS Animation, the animation-wide default timing function for its keyframes, or null when it has none.
    const TimingFunction* animationWideTimingFunction { nullptr };
};

class ResolvedKeyframes {
public:
    ResolvedKeyframes()
        : m_identifier(nextAnonymousIdentifier())
    { }
    explicit ResolvedKeyframes(const KeyframesIdentifier& identifier)
        : m_identifier(identifier)
    { }
    ~ResolvedKeyframes();

    ResolvedKeyframes& operator=(ResolvedKeyframes&&) = default;
    bool operator==(const ResolvedKeyframes&) const;

    const KeyframesIdentifier& identifier() const LIFETIME_BOUND { return m_identifier; }
    const AtomString& keyframesName() const LIFETIME_BOUND { return std::holds_alternative<AtomString>(m_identifier) ? std::get<AtomString>(m_identifier) : nullAtom(); }
    const WTF::String& acceleratedAnimationName() const LIFETIME_BOUND;

    void insert(BlendingKeyframe&&);

    void addProperty(const AnimatableCSSProperty&);
    bool containsProperty(const AnimatableCSSProperty&) const;
    const HashSet<AnimatableCSSProperty>& properties() const LIFETIME_BOUND { return m_properties; }

    bool containsAnimatableCSSProperty() const;
    bool NODELETE containsDirectionAwareProperty() const;

    void clear();
    bool isEmpty() const { return m_keyframes.isEmpty(); }
    size_t size() const { return m_keyframes.size(); }
    const BlendingKeyframe& operator[](size_t index) const LIFETIME_BOUND { return m_keyframes[index]; }

    void copyKeyframes(const ResolvedKeyframes&);
    bool hasImplicitKeyframes() const;
    bool hasImplicitKeyframeForProperty(AnimatableCSSProperty) const;
    void fillImplicitKeyframes(const ImplicitKeyframesContext&, const Style::ComputedStyle& elementStyle);

    auto begin() const LIFETIME_BOUND { return m_keyframes.begin(); }
    auto end() const LIFETIME_BOUND { return m_keyframes.end(); }

    bool NODELETE usesContainerUnits() const;
    bool usesViewportUnits() const;
    bool NODELETE usesTreeCountingFunctions() const;
    bool usesRelativeFontWeight() const { return m_usesRelativeFontWeight; }
    bool hasSubstitutionFunctions() const { return m_containsSubstitutionFunctions; }
    bool hasColorSetToCurrentColor() const;
    bool NODELETE hasPropertySetToCurrentColor() const;
    const HashSet<AnimatableCSSProperty>& NODELETE propertiesSetToInherit() const LIFETIME_BOUND;
    bool hasPropertiesWithRevertRuleOrLayer() const { return m_hasPropertiesWithRevertRuleOrLayer; }

    void updatePropertiesMetadata(const StyleProperties&);

    bool hasWidthDependentTransform() const { return m_hasWidthDependentTransform; }
    bool hasHeightDependentTransform() const { return m_hasHeightDependentTransform; }
    bool hasDiscreteTransformInterval() const { return m_hasDiscreteTransformInterval; }
    bool hasExplicitlyInheritedKeyframeProperty() const { return m_hasExplicitlyInheritedKeyframeProperty; }
    bool usesAnchorFunctions() const { return m_usesAnchorFunctions; }
    bool hasKeyframeNotUsingRangeOffset() const { return m_hasKeyframeNotUsingRangeOffset; }
    bool animatesOffsetDistanceToPercentOrCalculated() const { return m_animatesOffsetDistanceToPercentOrCalculated; }

    void updatedComputedOffsets(NOESCAPE const Function<double(const BlendingKeyframe::Offset&)>&);
    bool hasKeyframeWithUnresolvedComputedOffset() const;

private:
    void analyzeKeyframe(const BlendingKeyframe&);

    static uint64_t nextAnonymousIdentifier();

    KeyframesIdentifier m_identifier;
    mutable WTF::String m_acceleratedAnimationName;
    Vector<BlendingKeyframe> m_keyframes; // Kept sorted by key.
    HashSet<AnimatableCSSProperty> m_properties; // The properties being animated.
    HashSet<AnimatableCSSProperty> m_explicitToProperties; // The properties with an explicit value for the 100% keyframe.
    HashSet<AnimatableCSSProperty> m_explicitFromProperties; // The properties with an explicit value for the 0% keyframe.
    HashSet<AnimatableCSSProperty> m_propertiesSetToInherit;
    HashSet<AnimatableCSSProperty> m_propertiesSetToCurrentColor;
    bool m_usesRelativeFontWeight : 1 { false };
    bool m_containsSubstitutionFunctions : 1 { false };
    bool m_usesAnchorFunctions : 1 { false };
    bool m_hasWidthDependentTransform : 1 { false };
    bool m_hasHeightDependentTransform : 1 { false };
    bool m_hasDiscreteTransformInterval : 1 { false };
    bool m_hasExplicitlyInheritedKeyframeProperty : 1 { false };
    bool m_hasKeyframeNotUsingRangeOffset : 1 { false };
    bool m_hasPropertiesWithRevertRuleOrLayer : 1 { false };
    bool m_animatesOffsetDistanceToPercentOrCalculated : 1 { false };
};

} // namespace Style

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_KEYFRAME_INTERPOLATION_KEYFRAME(BlendingKeyframe, isBlendingKeyframe());
