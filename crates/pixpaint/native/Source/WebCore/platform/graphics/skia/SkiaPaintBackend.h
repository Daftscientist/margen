// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include "PaintBackend.h"
namespace WebCore {
class SkiaPaintBackend final : public PaintBackend {
public:

    RefPtr<ImageBuffer> createImageBuffer(const FloatSize&, RenderingMode, RenderingPurpose, float, const DestinationColorSpace&, ImageBufferFormat, const ImageBufferCreationContext&) final;
    std::unique_ptr<SerializedImageBuffer> serialize(ImageBuffer&) final;
    Ref<PathImpl> createPlatformPathImpl() final;
    Ref<PathImpl> createPlatformPathImpl(const PathStream&) final;
    void fillGradient(Gradient&, GraphicsContext&, const FloatRect&) final;
    std::unique_ptr<FilterEffectApplier> createFilterEffectApplier(const FilterEffect&, FilterRenderingMode) final;
    Ref<PreparedGlyphRun> prepareGlyphRun(const PaintFont&, std::span<const GlyphBufferGlyph>, std::span<const GlyphBufferAdvance>, FontSmoothingMode) final;
    Ref<ControlFactory> createControlFactory() final;
    RefPtr<NativeImage> createNativeImage(DecodedFrame&&, std::optional<GainMap>&&) final;
    bool convertImagePixels(const ConstPixelBufferConversionView&, const PixelBufferConversionView&, const IntSize&) final;
    void releaseMemory(WTF::Critical) final;
};
WEBCORE_EXPORT void installSkiaPaintBackend();
// Makes glyph outlines (Font::pathForGlyph) Skia paths of the font's glyphs; installSkiaPaintBackend() calls it. Defined in FontPaintSkia.cpp.
void installSkiaGlyphPaths();
// Whether the installed paint backend is the Skia one (false when none is, or another backend was installed first).
WEBCORE_EXPORT bool isSkiaPaintBackendInstalled();
}
