// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#pragma once

#include "margen/margen.h"
#include <string>

namespace Margen {

// Tool helpers built on the public API: one process-wide engine, one page per document.

// Creates the process-wide engine on first use and returns it.
Engine& toolEngine();

// Renders a document at width x height (device pixel ratio 1). mimeType is "text/html",
// "application/xhtml+xml" or "image/svg+xml". content holds the bytes of the file (Page::loadBytes).
bool renderDocument(const std::string& content, const std::string& mimeType, const std::string& url,
    int width, int height, Bitmap& out, std::string& error);

} // namespace Margen
