// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

// G3 D2: per-layer state owned by a Document, a TreeScope or an element's rare data, created lazily by the
// provider of its layer. The lower object only knows this base and destroys it through the vtable.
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
