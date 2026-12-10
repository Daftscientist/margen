/**
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2004-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2011 Research In Motion Limited. All rights reserved.
 * Copyright (C) 2013 Intel Corporation. All rights reserved.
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
#include "MutableStyleProperties.h"

#include "CSSStyleProperties.h"
#include "StyledElement.h"
#include <wtf/Ref.h>

namespace WebCore {

// The CSSOM side of MutableStyleProperties (split out of css/StyleProperties.cpp and css/MutableStyleProperties.cpp).

CSSStyleProperties* MutableStyleProperties::cssStyleProperties()
{
    return static_cast<CSSStyleProperties*>(m_cssomWrapper.get());
}

CSSStyleProperties& MutableStyleProperties::ensureCSSStyleProperties()
{
    if (m_cssomWrapper) {
        auto& wrapper = static_cast<CSSStyleProperties&>(*m_cssomWrapper);
        ASSERT(!wrapper.parentRule());
        ASSERT(!wrapper.parentElement());
        return wrapper;
    }
    lazyInitialize(m_cssomWrapper, makeUniqueWithoutRefCountedCheck<PropertySetCSSStyleProperties>(*this));
    return static_cast<CSSStyleProperties&>(*m_cssomWrapper);
}

CSSStyleProperties& MutableStyleProperties::ensureInlineCSSStyleProperties(StyledElement& parentElement)
{
    if (!m_cssomWrapper)
        lazyInitialize(m_cssomWrapper, makeUniqueWithoutRefCountedCheck<InlineCSSStyleProperties>(*this, parentElement));
    auto& wrapper = static_cast<CSSStyleProperties&>(*m_cssomWrapper);
    ASSERT(wrapper.parentElement() == &parentElement);
    return wrapper;
}

} // namespace WebCore
