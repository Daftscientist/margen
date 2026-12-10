/*
 * Copyright (C) 2018-2019 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include "QualifiedName.h"
#include "SVGAttributeAnimator.h"
#include <optional>
#include <wtf/HashMap.h>
#include <wtf/HashSet.h>
#include <wtf/RefPtr.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class SVGAnimatedPropertyBase;
class SVGProperty;

// The recursive walks over an owner's accessors and those of its base types are operations on the accessor, chosen by a value and run by one
// non-template function per owner (a functor type per call site made one instantiation of the walk per owner, per caller and per base type:
// 852 of them, about 600 KB of the svgdom closure). The registry's public operations are written once on top of the two walks.
enum class SVGAccessorEnumeration : uint8_t { PropertyAttributeName, AnimatedPropertyAttributeName, DetachAll, SynchronizeAll };

struct SVGAccessorEnumerationState {
    const SVGProperty* property { nullptr };
    const SVGAnimatedPropertyBase* animatedProperty { nullptr };
    QualifiedName attributeName { nullQName() };
    HashMap<QualifiedName, String> attributes;
};

enum class SVGAccessorLookup : uint8_t { SetDirty, Synchronize, IsAnimatedProperty, CreateAnimator, AppendAnimatedInstance };

struct SVGAccessorLookupState {
    SVGAnimatedPropertyBase* animatedProperty { nullptr };
    SVGAttributeAnimator* animator { nullptr };
    std::optional<String> value;
    bool isAnimatedProperty { false };
    RefPtr<SVGAttributeAnimator> createdAnimator;
    AnimationMode animationMode { AnimationMode::None };
    CalcMode calcMode { CalcMode::Linear };
    bool isAccumulated { false };
    bool isAdditive { false };
};

// The attributes whose animation changes style (one table, not one per owner type).
bool isAnimatedStyleAttributeName(const QualifiedName&);

class SVGPropertyRegistry {
public:
    SVGPropertyRegistry() = default;
    virtual ~SVGPropertyRegistry() = default;

    // What an owner type's registry answers for itself: the walks over its accessors and base types' accessors, the fast per-element
    // property lookup (null when the element has none), and whether an attribute of its own is an animated length.
    virtual bool enumerate(SVGAccessorEnumeration, SVGAccessorEnumerationState&) const = 0;
    virtual bool lookup(const QualifiedName&, SVGAccessorLookup, SVGAccessorLookupState&) const = 0;
    virtual SVGAnimatedPropertyBase* fastAnimatedProperty(const QualifiedName&) const = 0;
    virtual bool ownsAnimatedLengthAttribute(const QualifiedName&) const = 0;

    void detachAllProperties() const;
    QualifiedName propertyAttributeName(const SVGProperty&) const;
    QualifiedName animatedPropertyAttributeName(const SVGAnimatedPropertyBase&) const;
    void setAnimatedPropertyDirty(const QualifiedName&, SVGAnimatedPropertyBase&) const;
    std::optional<String> synchronize(const QualifiedName&) const;
    HashMap<QualifiedName, String> synchronizeAllAttributes() const;

    bool isAnimatedPropertyAttribute(const QualifiedName&) const;
    bool isAnimatedStylePropertyAttribute(const QualifiedName&) const;
    RefPtr<SVGAttributeAnimator> createAnimator(const QualifiedName&, AnimationMode, CalcMode, bool isAccumulated, bool isAdditive) const;
    void appendAnimatedInstance(const QualifiedName& attributeName, SVGAttributeAnimator&) const;
};

}
