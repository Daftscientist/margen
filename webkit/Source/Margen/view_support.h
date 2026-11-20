// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// Helpers of the demo viewer that only use the public API: text measurement by the engine, and finding the
// link under a point from a page snapshot.
#pragma once

#include "margen/margen.h"
#include <string>
#include <vector>

namespace MargenView {

// Widths (CSS pixels) of single-line texts rendered with `css` (declarations for a span), measured by a
// scratch page of the engine.
std::vector<double> measureTexts(Margen::Engine&, const std::vector<std::string>& texts, const std::string& css);

// The absolute URL of the link (an <a href>) under a point of the page (CSS pixels, scroll applied), or empty.
std::string linkAt(Margen::Page&, const std::string& baseUrl, double x, double y);

// The id of the <input> or <select> at a point (CSS pixels, scroll applied), or empty (none, or no id).
std::string controlIdAt(Margen::Page&, double x, double y);

// Resolves a reference against a base URL (file: URLs, fragments, relative paths).
std::string resolveUrl(const std::string& base, const std::string& reference);

} // namespace MargenView
