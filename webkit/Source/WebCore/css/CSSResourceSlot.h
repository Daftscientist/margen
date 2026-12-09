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
#include <wtf/URL.h>

namespace WebCore {

enum class CachePolicy : uint8_t;

class CSSResourceSlot : public AbstractRefCounted {
public:
    enum class ResourceKind : uint8_t { Image, Font, StyleSheet, ImportFetch, SVGDocument };

    virtual ~CSSResourceSlot() = default;
    virtual ResourceKind kind() const = 0;
    // Visits the slot itself when it holds a resource (nothing when it does not), and stops at the first true. The
    // facts below describe that resource; they are the only view the model has of it.
    virtual bool traverseSubresources(NOESCAPE const Function<bool(const CSSResourceSlot&)>&) const = 0;
    virtual URL url() const = 0;
    virtual bool isLoading() const = 0;
    virtual bool loadFailedOrCanceled() const = 0;
    // True when the resource would need revalidation under the policy (a parsed sheet that holds it cannot be reused).
    virtual bool needsRevalidation(CachePolicy) const = 0;
};

} // namespace WebCore
