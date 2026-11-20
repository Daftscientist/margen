// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "RenderPage.h"

#include <memory>

namespace Margen {

Engine& toolEngine()
{
    static std::unique_ptr<Engine> engine = Engine::create();
    return *engine;
}

bool renderDocument(const std::string& utf8Content, const std::string& mimeType, const std::string& url,
    int width, int height, Bitmap& out, std::string& error)
{
    static unsigned counter = 0;
    auto page = toolEngine().createPage("tool-" + std::to_string(counter++), width, height, 1.0f);
    if (!page) {
        error = "cannot create page";
        return false;
    }
    // The tools measure the engine itself (reftests compare against standards-suite expectations that
    // include quirks mode), so they keep native quirks handling instead of Margen's forced standards mode.
    page->setForceStandardsMode(false);
    if (!page->loadHTML(utf8Content, url, mimeType)) {
        error = "cannot load document";
        return false;
    }
    if (!page->paint(out)) {
        error = "cannot paint";
        return false;
    }
    return true;
}

} // namespace Margen
