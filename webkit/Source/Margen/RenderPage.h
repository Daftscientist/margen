// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <string>

namespace Margen {

// Tool helpers built on the public API: one process-wide engine, one page per document.

// Creates the process-wide engine on first use and returns it.
Engine& toolEngine();

// Renders a document at width x height (device pixel ratio 1). mimeType is "text/html",
// "application/xhtml+xml" or "image/svg+xml".
bool renderDocument(const std::string& utf8Content, const std::string& mimeType, const std::string& url,
    int width, int height, Bitmap& out, std::string& error);

} // namespace Margen
