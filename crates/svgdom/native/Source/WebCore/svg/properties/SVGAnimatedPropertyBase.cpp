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

#include "config.h"
#include "SVGAnimatedPropertyBase.h"

#include "SVGElement.h"
#include "SVGNames.h"
#include "SVGPropertyOwnerRegistry.h"
#include "SVGPropertyRegistry.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

SVGAnimatedPropertyBase::SVGAnimatedPropertyBase(SVGElement* contextElement)
    : m_contextElement(contextElement)
{
}

SVGElement* SVGAnimatedPropertyBase::contextElement() const
{
    return m_contextElement.get();
}

SVGPropertyOwner* SVGAnimatedPropertyBase::owner() const
{
    return m_contextElement.get();
}

void SVGAnimatedPropertyBase::commitPropertyChange(SVGProperty*)
{
    if (!m_contextElement)
        return;
    RefPtr protectedContextElement = m_contextElement.get();
    protectedContextElement->commitPropertyChange(*this);
}

void addSVGAccessor(SVGAccessorMap& map, const QualifiedName& attributeName, const void* accessor)
{
    map.add(attributeName, accessor);
}

const void* findSVGAccessor(const SVGAccessorMap& map, const QualifiedName& attributeName)
{
    auto it = map.find(attributeName);
    return it != map.end() ? it->value : nullptr;
}

bool isAnimatedStyleAttributeName(const QualifiedName& attributeName)
{
    static NeverDestroyed<HashSet<QualifiedName::QualifiedNameImpl*>> animatedStyleAttributes = std::initializer_list<QualifiedName::QualifiedNameImpl*> {
        SVGNames::cxAttr->impl(),
        SVGNames::cyAttr->impl(),
        SVGNames::rAttr->impl(),
        SVGNames::rxAttr->impl(),
        SVGNames::ryAttr->impl(),
        SVGNames::heightAttr->impl(),
        SVGNames::widthAttr->impl(),
        SVGNames::xAttr->impl(),
        SVGNames::yAttr->impl()
    };
    return animatedStyleAttributes.get().contains(attributeName.impl());
}

// SVGPropertyRegistry: the operations every owner type shares, on top of its enumerate() and lookup().

QualifiedName SVGPropertyRegistry::propertyAttributeName(const SVGProperty& property) const
{
    SVGAccessorEnumerationState state;
    state.property = &property;
    enumerate(SVGAccessorEnumeration::PropertyAttributeName, state);
    return state.attributeName;
}

QualifiedName SVGPropertyRegistry::animatedPropertyAttributeName(const SVGAnimatedPropertyBase& animatedProperty) const
{
    SVGAccessorEnumerationState state;
    state.animatedProperty = &animatedProperty;
    enumerate(SVGAccessorEnumeration::AnimatedPropertyAttributeName, state);
    return state.attributeName;
}

void SVGPropertyRegistry::setAnimatedPropertyDirty(const QualifiedName& attributeName, SVGAnimatedPropertyBase& animatedProperty) const
{
    if (RefPtr property = fastAnimatedProperty(attributeName)) {
        property->setDirty();
        return;
    }

    SVGAccessorLookupState state;
    state.animatedProperty = &animatedProperty;
    lookup(attributeName, SVGAccessorLookup::SetDirty, state);
}

// Detach all the properties recursively from their OwnerTypes.
void SVGPropertyRegistry::detachAllProperties() const
{
    SVGAccessorEnumerationState state;
    enumerate(SVGAccessorEnumeration::DetachAll, state);
}

// Finds the property whose name is attributeName and returns the synchronize string through the associated SVGMemberAccessor.
std::optional<String> SVGPropertyRegistry::synchronize(const QualifiedName& attributeName) const
{
    if (RefPtr property = fastAnimatedProperty(attributeName))
        return property->synchronize();

    SVGAccessorLookupState state;
    lookup(attributeName, SVGAccessorLookup::Synchronize, state);
    return state.value;
}

// Enumerate recursively the SVGMemberAccessors of the OwnerType and all its BaseTypes.
// Collect all the pairs <AttributeName, String> only for the dirty properties.
HashMap<QualifiedName, String> SVGPropertyRegistry::synchronizeAllAttributes() const
{
    SVGAccessorEnumerationState state;
    enumerate(SVGAccessorEnumeration::SynchronizeAll, state);
    return WTF::move(state.attributes);
}

bool SVGPropertyRegistry::isAnimatedPropertyAttribute(const QualifiedName& attributeName) const
{
    if (fastAnimatedProperty(attributeName))
        return true;

    SVGAccessorLookupState state;
    lookup(attributeName, SVGAccessorLookup::IsAnimatedProperty, state);
    return state.isAnimatedProperty;
}

bool SVGPropertyRegistry::isAnimatedStylePropertyAttribute(const QualifiedName& attributeName) const
{
    return ownsAnimatedLengthAttribute(attributeName) && isAnimatedStyleAttributeName(attributeName);
}

RefPtr<SVGAttributeAnimator> SVGPropertyRegistry::createAnimator(const QualifiedName& attributeName, AnimationMode animationMode, CalcMode calcMode, bool isAccumulated, bool isAdditive) const
{
    SVGAccessorLookupState state;
    state.animationMode = animationMode;
    state.calcMode = calcMode;
    state.isAccumulated = isAccumulated;
    state.isAdditive = isAdditive;
    lookup(attributeName, SVGAccessorLookup::CreateAnimator, state);
    return WTF::move(state.createdAnimator);
}

void SVGPropertyRegistry::appendAnimatedInstance(const QualifiedName& attributeName, SVGAttributeAnimator& animator) const
{
    SVGAccessorLookupState state;
    state.animator = &animator;
    lookup(attributeName, SVGAccessorLookup::AppendAnimatedInstance, state);
}

}
