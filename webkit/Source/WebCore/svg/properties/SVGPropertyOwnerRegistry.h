/*
 * Copyright (C) 2018-2024 Apple Inc. All rights reserved.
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

#include "SVGAnimatedPropertyAccessorImpl.h"
#include "SVGAnimatedPropertyPairAccessorImpl.h"
#include "SVGPropertyAccessorImpl.h"
#include "SVGPropertyRegistry.h"
#include <wtf/HashMap.h>

namespace WebCore {

class SVGRectElement;
class SVGCircleElement;

class SVGAttributeAnimator;
class SVGConditionalProcessingAttributes;

template<typename T>
concept HasFastPropertyForAttribute = requires(const T& element, const QualifiedName& name)
{
    { element.propertyForAttribute(name) } -> std::same_as<SVGAnimatedPropertyBase*>;
};

struct SVGAttributeHashTranslator {
    static unsigned hash(const QualifiedName& key)
    {
        if (key.hasPrefix()) {
            QualifiedNameComponents components = { nullAtom().impl(), key.localName().impl(), key.namespaceURI().impl() };
            return computeHash(components);
        }
        return DefaultHash<QualifiedName>::hash(key);
    }
    static bool equal(const QualifiedName& a, const QualifiedName& b) { return a.matches(b); }

    static constexpr bool safeToCompareToEmptyOrDeleted = false;
    static constexpr bool hasHashInValue = true;
};

// The map every owner type keeps, type-erased (one HashMap instantiation, and one copy of its add and find code, for every owner type).
using SVGAccessorMap = HashMap<QualifiedName, const void*, SVGAttributeHashTranslator>;
void addSVGAccessor(SVGAccessorMap&, const QualifiedName&, const void* accessor);
const void* findSVGAccessor(const SVGAccessorMap&, const QualifiedName&);

template<typename OwnerType, typename... BaseTypes>
class SVGPropertyOwnerRegistry : public SVGPropertyRegistry {
    WTF_MAKE_TZONE_ALLOCATED_TEMPLATE(SVGPropertyOwnerRegistry);
public:
    SVGPropertyOwnerRegistry(OwnerType& owner)
        : m_owner(owner)
    {
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGStringList> SVGConditionalProcessingAttributes::*property>
    static void registerConditionalProcessingAttributeProperty()
    {
        registerProperty(attributeName, SVGConditionalProcessingAttributeAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGTransformList> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGTransformListAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedBoolean> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedBooleanAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, typename EnumType, const Ref<SVGAnimatedEnumeration> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedEnumerationAccessor<OwnerType, EnumType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedInteger> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedIntegerAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedLength> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedLengthAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedLengthList> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedLengthListAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedNumber> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedNumberAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedNumberList> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedNumberListAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedAngle> OwnerType::*property1, const Ref<SVGAnimatedOrientType> OwnerType::*property2>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedAngleOrientAccessor<OwnerType>::template singleton<property1, property2>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedPathSegList> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedPathSegListAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedPointList> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedPointListAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedPreserveAspectRatio> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedPreserveAspectRatioAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedRect> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedRectAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedString> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedStringAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedTransformList> OwnerType::*property>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedTransformListAccessor<OwnerType>::template singleton<property>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedInteger> OwnerType::*property1, const Ref<SVGAnimatedInteger> OwnerType::*property2>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedIntegerPairAccessor<OwnerType>::template singleton<property1, property2>());
    }

    template<const LazyNeverDestroyed<const QualifiedName>& attributeName, const Ref<SVGAnimatedNumber> OwnerType::*property1, const Ref<SVGAnimatedNumber> OwnerType::*property2>
    static void registerProperty()
    {
        registerProperty(attributeName, SVGAnimatedNumberPairAccessor<OwnerType>::template singleton<property1, property2>());
    }

    // Enumerate all the SVGMemberAccessors recursively, applying the operation to each (the owner is converted to the base types' owner
    // types as the walk descends) till an operation reports that it is done (returns false).
    NEVER_INLINE static bool enumerateRecursively(SVGAccessorEnumeration operation, SVGAccessorEnumerationState& state, OwnerType& owner)
    {
        for (const auto& entry : attributeNameToAccessorMap()) {
            auto* accessor = accessorOf(entry.value);
            switch (operation) {
            case SVGAccessorEnumeration::PropertyAttributeName:
                if (accessor->matches(owner, *state.property)) {
                    state.attributeName = entry.key;
                    return false;
                }
                break;
            case SVGAccessorEnumeration::AnimatedPropertyAttributeName:
                if (accessor->matches(owner, *state.animatedProperty)) {
                    state.attributeName = entry.key;
                    return false;
                }
                break;
            case SVGAccessorEnumeration::DetachAll:
                accessor->detach(owner);
                break;
            case SVGAccessorEnumeration::SynchronizeAll:
                if (auto string = accessor->synchronize(owner))
                    state.attributes.add(entry.key, *string);
                break;
            }
        }
        return enumerateRecursivelyBaseTypes(operation, state, owner);
    }

    NEVER_INLINE static bool lookupRecursivelyAndApply(const QualifiedName& attributeName, SVGAccessorLookup operation, SVGAccessorLookupState& state, OwnerType& owner)
    {
        auto* accessor = findAccessor(attributeName);
        if (!accessor)
            return lookupRecursivelyAndApplyBaseTypes(attributeName, operation, state, owner);
        switch (operation) {
        case SVGAccessorLookup::SetDirty:
            accessor->setDirty(owner, *state.animatedProperty);
            break;
        case SVGAccessorLookup::Synchronize:
            state.value = accessor->synchronize(owner);
            break;
        case SVGAccessorLookup::IsAnimatedProperty:
            state.isAnimatedProperty = accessor->isAnimatedProperty();
            break;
        case SVGAccessorLookup::CreateAnimator:
            state.createdAnimator = accessor->createAnimator(owner, attributeName, state.animationMode, state.calcMode, state.isAccumulated, state.isAdditive);
            break;
        case SVGAccessorLookup::AppendAnimatedInstance:
            accessor->appendAnimatedInstance(owner, *state.animator);
            break;
        }
        return true;
    }

    // Returns true if OwnerType owns a property whose name is attributeName.
    static bool isKnownAttribute(const QualifiedName& attributeName)
    {
        return findAccessor(attributeName);
    }

    // Returns true if OwnerType owns a property whose name is attributeName
    // and its type is SVGAnimatedLength.
    static bool isAnimatedLengthAttribute(const QualifiedName& attributeName)
    {
        if (const auto* accessor = findAccessor(attributeName))
            return accessor->isAnimatedLength();
        return false;
    }

    // The four things only this owner type can answer; every operation of SVGPropertyRegistry is written once on top of them.
    bool enumerate(SVGAccessorEnumeration operation, SVGAccessorEnumerationState& state) const override
    {
        return enumerateRecursively(operation, state, m_owner);
    }

    bool lookup(const QualifiedName& attributeName, SVGAccessorLookup operation, SVGAccessorLookupState& state) const override
    {
        return lookupRecursivelyAndApply(attributeName, operation, state, m_owner);
    }

    SVGAnimatedPropertyBase* fastAnimatedProperty(const QualifiedName& attributeName) const override
    {
        return fastAnimatedPropertyLookup(m_owner, attributeName);
    }

    bool ownsAnimatedLengthAttribute(const QualifiedName& attributeName) const override
    {
        return isAnimatedLengthAttribute(attributeName);
    }

    static inline SVGAnimatedPropertyBase* fastAnimatedPropertyLookup(OwnerType& owner, const QualifiedName& attributeName)
    {
        if constexpr (HasFastPropertyForAttribute<OwnerType>)
            return owner.propertyForAttribute(attributeName);
        else {
            static_assert(!std::is_same_v<OwnerType, SVGRectElement> && !std::is_same_v<OwnerType, SVGCircleElement>, "Element should use fast property path");
            return nullptr;
        }
    }

private:
    // Singleton map for every OwnerType.
    // The values are the registered accessors of OwnerType; the map does not name the type, so its code is shared by every owner.
    using QualifiedNameAccessorHashMap = SVGAccessorMap;
    static const SVGMemberAccessor<OwnerType>* accessorOf(const void* value) { return static_cast<const SVGMemberAccessor<OwnerType>*>(value); }

    static QualifiedNameAccessorHashMap& attributeNameToAccessorMap()
    {
        static NeverDestroyed<QualifiedNameAccessorHashMap> attributeNameToAccessorMap;
        return attributeNameToAccessorMap;
    }

    static void registerProperty(const QualifiedName& attributeName, const SVGMemberAccessor<OwnerType>& propertyAccessor)
    {
        addSVGAccessor(attributeNameToAccessorMap(), attributeName, &propertyAccessor);
    }

    template<size_t I = 0>
    static bool enumerateRecursivelyBaseTypes(SVGAccessorEnumeration, SVGAccessorEnumerationState&, OwnerType&)
        requires (I == sizeof...(BaseTypes))
    {
        return true;
    }

    template<size_t I = 0>
    static bool enumerateRecursivelyBaseTypes(SVGAccessorEnumeration operation, SVGAccessorEnumerationState& state, OwnerType& owner)
        requires (I < sizeof...(BaseTypes))
    {
        using BaseType = std::tuple_element_t<I, std::tuple<BaseTypes...>>;

        if (!BaseType::PropertyRegistry::enumerateRecursively(operation, state, owner))
            return false;

        return enumerateRecursivelyBaseTypes<I + 1>(operation, state, owner);
    }

    static const SVGMemberAccessor<OwnerType>* findAccessor(const QualifiedName& attributeName)
    {
        return accessorOf(findSVGAccessor(attributeNameToAccessorMap(), attributeName));
    }

    template<size_t I = 0>
    static bool lookupRecursivelyAndApplyBaseTypes(const QualifiedName&, SVGAccessorLookup, SVGAccessorLookupState&, OwnerType&)
        requires (I == sizeof...(BaseTypes))
    {
        return false;
    }

    template<size_t I = 0>
    static bool lookupRecursivelyAndApplyBaseTypes(const QualifiedName& attributeName, SVGAccessorLookup operation, SVGAccessorLookupState& state, OwnerType& owner)
        requires (I < sizeof...(BaseTypes))
    {
        using BaseType = std::tuple_element_t<I, std::tuple<BaseTypes...>>;

        if (BaseType::PropertyRegistry::lookupRecursivelyAndApply(attributeName, operation, state, owner))
            return true;

        return lookupRecursivelyAndApplyBaseTypes<I + 1>(attributeName, operation, state, owner);
    }

    OwnerType& m_owner;
};

#define TZONE_TEMPLATE_PARAMS template<typename OwnerType, typename... BaseTypes>
#define TZONE_TYPE SVGPropertyOwnerRegistry<OwnerType, BaseTypes...>

WTF_MAKE_TZONE_ALLOCATED_TEMPLATE_IMPL_WITH_MULTIPLE_OR_SPECIALIZED_PARAMETERS();

#undef TZONE_TEMPLATE_PARAMS
#undef TZONE_TYPE

} // namespace WebCore
