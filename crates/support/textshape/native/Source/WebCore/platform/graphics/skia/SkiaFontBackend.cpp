// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The Skia font backend's entry point: the FontBackend that fontcore asks for each thread's font cache backend, and
// installSkiaFontBackend(), which the host calls once (the Margen platform strategies, and the tests of the crates
// that need real fonts). The list of web font formats is the Skia port's FontCustomPlatformData::supportsFormat
// (skia/FontCustomPlatformDataSkia.cpp).

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

#include <wtf/Threading.h>

#if USE(SKIA_OPENTYPE_SVG)
#include <skia/core/SkGraphics.h>
#include <skia/modules/svg/SkSVGOpenTypeSVGDecoder.h>
#endif

namespace WebCore {

namespace {

class SkiaFontBackend final : public FontBackend {
public:
    std::unique_ptr<FontCacheBackend> createFontCache() final
    {
        return std::make_unique<SkiaFontCache>();
    }

    bool supportsFontFormat(const String& format) final
    {
        return equalLettersIgnoringASCIICase(format, "truetype"_s)
            || equalLettersIgnoringASCIICase(format, "opentype"_s)
#if HAVE(WOFF_SUPPORT) || USE(WOFF2)
            || equalLettersIgnoringASCIICase(format, "woff2"_s)
#if ENABLE(VARIATION_FONTS)
            || equalLettersIgnoringASCIICase(format, "woff2-variations"_s)
#endif
#endif
#if ENABLE(VARIATION_FONTS)
            || equalLettersIgnoringASCIICase(format, "woff-variations"_s)
            || equalLettersIgnoringASCIICase(format, "truetype-variations"_s)
            || equalLettersIgnoringASCIICase(format, "opentype-variations"_s)
#endif
            || equalLettersIgnoringASCIICase(format, "woff"_s)
            || equalLettersIgnoringASCIICase(format, "svg"_s);
    }
};

SkiaFontBackend* installedSkiaBackend { nullptr };

} // namespace

void installSkiaFontBackend()
{
    // WTF's callOnce, not std::call_once: it is safe across the threads a margen-platform host starts.
    static OnceFlag once;
    callOnce(once, [] {
        auto backend = std::make_unique<SkiaFontBackend>();
        installedSkiaBackend = backend.get();
        installFontBackend(WTF::move(backend));
#if USE(SKIA_OPENTYPE_SVG)
        // Without it, glyphs that a font draws with SVG are blank. WebKitGTK does this in main() of its web process.
        SkGraphics::SetOpenTypeSVGDecoderFactory(SkSVGOpenTypeSVGDecoder::Make);
#endif
    });
}

bool isSkiaFontBackendInstalled()
{
    return installedSkiaBackend && fontBackend() == installedSkiaBackend;
}

} // namespace WebCore

#endif // USE(SKIA)
