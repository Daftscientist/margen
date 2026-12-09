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
    Ref<GraphicsLayer> createGraphicsLayer(GraphicsLayerType, GraphicsLayerClient&) final;
    Ref<ControlFactory> createControlFactory() final;
};
// Installs the null backend (a consumer without a rasteriser, such as an isolated crate test). paintBackend() has no fallback.
WEBCORE_EXPORT void installNullPaintBackend();
}
