// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

// G3 N1 (P0b): Element::ResolveComputedStyleMode, hoisted so that DOMStyleLayer::resolveComputedStyle() can take it.
// Normal: resolve the style of the element and its ancestors if it is missing or invalid. RenderedOnly: return null
// for an element in a display:none tree. Editability: as Normal, but a query container does not force a full update.
enum class ResolveComputedStyleMode : uint8_t { Normal, RenderedOnly, Editability };

} // namespace WebCore
