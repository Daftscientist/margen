// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "config.h"

#include "RenderPage.h"

#include <WebCore/FontRenderOptions.h>
#include <cstdlib>
#include <memory>
#include <mutex>

namespace Margen {

// Opt-in: MARGEN_PIXEL_ALIGNED_TEXT=1 paints text with fully hinted glyphs at whole-pixel origins.
//
// By default (this build is GTK4, so the platform settings are not followed) Skia paints with slight hinting
// and forced subpixel positioning: glyphs are placed at 1/4 px steps and advances stay fractional. Two layouts
// that place the same text a fraction of a pixel apart then paint different antialiasing, which an exact
// reftest comparison reports as a failure (KI-5: quotes, roman numerals, hyphens, marker content, baselines).
// Full hinting turns subpixel positioning off (FontPlatformData::platformDataInit), so glyph origins and
// advances are whole pixels. Measured in docs/ki/KI-5.md over the full tier: 71 tests gained (42 of them in
// KI-5) and one golden test lost (css/CSS2/floats-clear/floats-143.xht, a single pixel off by 2/255), so it
// stays off until that trade is accepted. Must run before the first font is created.
static void configureTextRendering()
{
    static std::once_flag once;
    std::call_once(once, [] {
        const char* value = std::getenv("MARGEN_PIXEL_ALIGNED_TEXT");
        if (!value || !*value || *value == '0')
            return;
        auto& options = WebCore::FontRenderOptions::singleton();
        options.setFollowSystemSettings(true);
        options.setHinting(WebCore::FontRenderOptions::Hinting::Full);
    });
}

Engine& toolEngine()
{
    static std::unique_ptr<Engine> engine = Engine::create();
    return *engine;
}

bool renderDocument(const std::string& utf8Content, const std::string& mimeType, const std::string& url,
    int width, int height, Bitmap& out, std::string& error)
{
    static unsigned counter = 0;
    configureTextRendering();
    auto page = toolEngine().createPage("tool-" + std::to_string(counter++), width, height, 1.0f);
    if (!page) {
        error = "cannot create page";
        return false;
    }
    // The tools measure the engine itself (reftests compare against standards-suite expectations that
    // include quirks mode), so they keep native quirks handling instead of Margen's forced standards mode.
    page->setForceStandardsMode(false);
    // Non-interactive render: transient overlay scrollbars must not depend on how long loading took.
    page->setOverlayScrollbarsHidden(true);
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
