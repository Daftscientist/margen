/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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
#include "CSSImageValue.h"

#include "CSSValueKeywords.h"
#include "CSSValuePool.h"
#include "CSSValueTypes+DeprecatedCSSOMValueCreation.h"
#include "DeprecatedCSSOMPrimitiveValue.h"

namespace WebCore {

CSSImageValue::CSSImageValue()
    : CSSValue(ClassType::Image)
    , m_isInvalid(true)
{
}

CSSImageValue::CSSImageValue(CSS::URL&& location, AtomString&& initiatorType)
    : CSSValue(ClassType::Image)
    , m_location(WTF::move(location))
    , m_initiatorType(WTF::move(initiatorType))
{
}

CSSImageValue::CSSImageValue(CSS::URL&& location, AtomString&& initiatorType, Ref<CSSResourceSlot>&& loadedResource)
    : CSSValue(ClassType::Image)
    , m_location(WTF::move(location))
    , m_initiatorType(WTF::move(initiatorType))
    , m_resourceSlot(WTF::move(loadedResource))
    , m_loadRequested(true)
{
}

Ref<CSSImageValue> CSSImageValue::create()
{
    return adoptRef(*new CSSImageValue);
}

Ref<CSSImageValue> CSSImageValue::create(CSS::URL location, AtomString initiatorType)
{
    return adoptRef(*new CSSImageValue(WTF::move(location), WTF::move(initiatorType)));
}

Ref<CSSImageValue> CSSImageValue::create(WTF::URL imageURL, AtomString initiatorType)
{
    return create(CSS::URL { .specified = imageURL.string(), .resolved = WTF::move(imageURL), .modifiers = { } }, WTF::move(initiatorType));
}

CSSImageValue::~CSSImageValue() = default;

Ref<CSSImageValue> CSSImageValue::copyForComputedStyle(const CSS::URL& resolvedURL) const
{
    if (resolvedURL == m_location)
        return const_cast<CSSImageValue&>(*this);

    auto result = create(resolvedURL);
    result->m_loadRequested = m_loadRequested;
    result->m_resourceSlot = m_resourceSlot;
    result->m_initiatorType = m_initiatorType;
    result->m_unresolvedValue = const_cast<CSSImageValue*>(this);
    return result;
}

Ref<CSSImageValue> CSSImageValue::copyWithResolvedURL(const WTF::URL& resolvedURL) const
{
    auto newLocation = m_location;
    newLocation.resolved = resolvedURL;
    auto result = create(WTF::move(newLocation));
    result->m_loadRequested = m_loadRequested;
    result->m_resourceSlot = m_resourceSlot;
    result->m_initiatorType = m_initiatorType;
    result->m_unresolvedValue = const_cast<CSSImageValue*>(this);
    return result;
}

bool CSSImageValue::isLoadedFromOpaqueSource() const
{
    return m_location.modifiers.loadedFromOpaqueSource == LoadedFromOpaqueSource::Yes;
}

bool CSSImageValue::isPending() const
{
    return !m_loadRequested;
}

void CSSImageValue::setLoadedResource(RefPtr<CSSResourceSlot>&& loadedResource)
{
    m_loadRequested = true;
    m_resourceSlot = WTF::move(loadedResource);
    for (RefPtr<CSSImageValue> imageValue = this; (imageValue = imageValue->m_unresolvedValue.get()); ) {
        imageValue->m_loadRequested = true;
        imageValue->m_resourceSlot = m_resourceSlot;
    }
}

bool CSSImageValue::customTraverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>& handler) const
{
    if (!m_loadRequested)
        return false;
    RefPtr resourceSlot = m_resourceSlot;
    return resourceSlot && resourceSlot->traverseSubresources(handler);
}

bool CSSImageValue::customMayDependOnBaseURL() const
{
    return WebCore::CSS::mayDependOnBaseURL(m_location);
}

bool CSSImageValue::equals(const CSSImageValue& other) const
{
    return m_location == other.m_location;
}

String CSSImageValue::customCSSText(const CSS::SerializationContext& context) const
{
    if (m_isInvalid)
        return ""_s;

    return CSS::serializationForCSS(context, m_location);
}

Ref<DeprecatedCSSOMValue> CSSImageValue::customCreateDeprecatedCSSOMWrapper(CSSStyleDeclaration& owner) const
{
    // We expose CSSImageValues as URI primitive values in the deprecated CSSOM to maintain old behavior.
    return CSS::createDeprecatedCSSOMValue(CSSValuePool::singleton(), owner, m_location);
}

} // namespace WebCore
