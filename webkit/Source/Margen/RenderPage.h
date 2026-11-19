// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Margen {

struct Bitmap {
    int width { 0 };
    int height { 0 };
    std::vector<uint8_t> rgba; // unpremultiplied RGBA8, row-major
};

// Initializes JavaScriptCore threading, WTF's main thread and WebCore's platform strategies. Idempotent.
void initializeEngine();

// Loads a document into a fresh off-screen Page (empty clients, scripting off), lays it out at
// width x height and paints it. mimeType is "text/html", "application/xhtml+xml" or "image/svg+xml".
// Must be called on the thread that first called initializeEngine().
bool renderDocument(const std::string& utf8Content, const std::string& mimeType, const std::string& url,
    int width, int height, Bitmap& out, std::string& error);

} // namespace Margen
