// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

// G3 D2: per-layer state owned by a Document, a TreeScope or an element's rare data, created lazily by the
// provider of its layer. The lower object only knows this base and destroys it through the vtable.
// A layer that bridges legacy storage with slot resolvers must select legacy storage only while no resolver
// is installed. Existing resolvers return null for an absent slot; ensure resolvers create the slot through
// the layer's createDocumentExtension/createElementExtension and must return a non-null extension. Ensuring
// operations use the ensure resolver; queries must not create slots or fall back when a slot is absent.
class DocumentExtension {
public:
    virtual ~DocumentExtension();
};

enum class DocumentExtensionSlot : uint8_t { Style, Render, Animation, SVG, Count };

class TreeScopeExtension {
public:
    virtual ~TreeScopeExtension();
};

enum class TreeScopeExtensionSlot : uint8_t { SVG, Count };

class ElementExtension {
public:
    virtual ~ElementExtension();
};

enum class ElementExtensionSlot : uint8_t { Animation, Count };

} // namespace WebCore
