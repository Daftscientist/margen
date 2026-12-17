// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include "PaintBackend.h"
namespace WebCore {
class NullPaintBackend final : public PaintBackend {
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
};
// Installs the null backend, for a consumer that needs a complete backend (image buffers, controls) and has no rasteriser. paintBackend() has no fallback. Paths and filter
// effects need no install (createBackendPathImpl, createBackendFilterEffectApplier), so the isolated crates, which link neither the null backend nor GraphicsContext, install nothing.
WEBCORE_EXPORT void installNullPaintBackend();
}
