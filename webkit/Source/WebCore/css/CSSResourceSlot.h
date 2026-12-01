/*
 * (C) 1999-2003 Lars Knoll (knoll@kde.org)
 * (C) 2002-2003 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2002-2025 Apple Inc. All rights reserved.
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

#include <wtf/AbstractRefCounted.h>
#include <wtf/Function.h>

namespace WebCore {
class CachedResource;

class CSSResourceSlot : public AbstractRefCounted {
public:
    enum class ResourceKind : uint8_t { Image, Font, StyleSheet, ImportFetch };

    virtual ~CSSResourceSlot() = default;
    virtual ResourceKind kind() const = 0;
    virtual bool traverseSubresources(NOESCAPE const Function<bool(const CachedResource&)>&) const = 0;
};

} // namespace WebCore
