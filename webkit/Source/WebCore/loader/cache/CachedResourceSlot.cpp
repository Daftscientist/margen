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

#include "config.h"
#include "CachedResourceSlot.h"

// The import fetches of style sheets were split out into CachedStyleSheetImport.cpp (cssparse) on 2026-12-17; what
// is left are the slots of images, fonts and SVG documents, which wait for the crates of those resources.

#include "CachedCSSStyleSheet.h"
#include "CachedFont.h"
#include "CachedImage.h"
#include "CachedSVGDocumentReference.h"

namespace WebCore {

template class CachedResourceSlot<CachedImage>;
template class CachedResourceSlot<CachedFont>;
template class CachedResourceSlot<CachedCSSStyleSheet>;

CachedImage* cachedImage(const CSSResourceSlot& slot)
{
    RELEASE_ASSERT(slot.kind() == CSSResourceSlot::ResourceKind::Image);
    return static_cast<const CachedResourceSlot<CachedImage>&>(slot).resource();
}

CachedFont* cachedFont(const CSSResourceSlot& slot)
{
    RELEASE_ASSERT(slot.kind() == CSSResourceSlot::ResourceKind::Font);
    return static_cast<const CachedResourceSlot<CachedFont>&>(slot).resource();
}

CachedSVGDocumentReference* cachedSVGDocumentReference(const CSSResourceSlot& slot)
{
    RELEASE_ASSERT(slot.kind() == CSSResourceSlot::ResourceKind::SVGDocument);
    return &const_cast<CachedSVGDocumentReference&>(static_cast<const CachedSVGDocumentReference&>(slot));
}

} // namespace WebCore
