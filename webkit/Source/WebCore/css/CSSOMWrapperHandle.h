/**
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2004-2023 Apple Inc. All rights reserved.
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

#pragma once

namespace WebCore {

// The CSSOM wrapper of a MutableStyleProperties (CSSStyleProperties, dom/cssom) is owned by the property set but defined by the CSSOM layer.
// The model sees only its destruction interface; CSSStyleProperties derives from this class, and the accessors that create or downcast the
// wrapper are defined in dom/cssom/StyleProperties+CSSOM.cpp.
class CSSOMWrapperHandle {
public:
    virtual ~CSSOMWrapperHandle() = default;
};

} // namespace WebCore
