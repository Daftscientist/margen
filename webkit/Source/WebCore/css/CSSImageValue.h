/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2004-2021 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

#include "CSSResourceSlot.h"
#include "CSSURL.h"
#include "CSSValue.h"
#include <wtf/Function.h>
#include <wtf/Ref.h>

namespace WebCore {

class CachedImage;
class DeprecatedCSSOMValue;
class CSSStyleDeclaration;

class CSSImageValue final : public CSSValue {
public:
    static Ref<CSSImageValue> NODELETE create();
    static Ref<CSSImageValue> create(CSS::URL, AtomString initiatorType = { });
    static Ref<CSSImageValue> create(WTF::URL, AtomString initiatorType = { });
    // A value for an image that is already loaded. Defined by the style layer (StyleImageCreation.cpp).
    static Ref<CSSImageValue> create(CachedImage&);
    ~CSSImageValue();

    Ref<CSSImageValue> copyForComputedStyle(const CSS::URL& resolvedURL) const;
    // A copy whose resolved URL is replaced. It shares this value's load state, and loading it also
    // completes the load of this value.
    Ref<CSSImageValue> copyWithResolvedURL(const WTF::URL&) const;

    bool NODELETE isPending() const;

    // The load state. A value is loaded at most once (Style::loadImage); the slot is null when the
    // request failed. The slot is shared with the values this one was copied from.
    bool loadRequested() const { return m_loadRequested; }
    CSSResourceSlot* resourceSlot() const { return m_resourceSlot.get(); }
    void setLoadedResource(RefPtr<CSSResourceSlot>&&);

    // Transitional accessor for the CSSOM and page callers; defined by the style layer (StyleImageCreation.cpp).
    CachedImage* cachedImage() const;

    const AtomString& initiatorType() const LIFETIME_BOUND { return m_initiatorType; }

    // Take care when using this, and read https://drafts.csswg.org/css-values/#relative-urls
    const CSS::URL& url() const LIFETIME_BOUND { return m_location; }

    String customCSSText(const CSS::SerializationContext&) const;

    Ref<DeprecatedCSSOMValue> customCreateDeprecatedCSSOMWrapper(CSSStyleDeclaration&) const;

    bool customTraverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>&) const;
    bool customMayDependOnBaseURL() const;

    bool equals(const CSSImageValue&) const;

    bool NODELETE isLoadedFromOpaqueSource() const;

    IterationStatus customVisitChildren(NOESCAPE const Function<IterationStatus(CSSValue&)>& func) const
    {
        if (m_unresolvedValue) {
            if (func(*m_unresolvedValue) == IterationStatus::Done)
                return IterationStatus::Done;
        }
        return IterationStatus::Continue;
    }

private:
    CSSImageValue();
    CSSImageValue(CSS::URL&&, AtomString&&);
    CSSImageValue(CSS::URL&&, AtomString&&, Ref<CSSResourceSlot>&&);

    CSS::URL m_location;
    AtomString m_initiatorType;
    RefPtr<CSSResourceSlot> m_resourceSlot;
    RefPtr<CSSImageValue> m_unresolvedValue;
    bool m_loadRequested { false };
    bool m_isInvalid { false };
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_CSS_VALUE(CSSImageValue, isImageValue())
