// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include "PaintBackend.h"
namespace WebCore {
class SkiaPaintBackend final : public PaintBackend {
public:
    bool filterSizeNeedsClamping(const FloatSize&) const final;
    FloatSize clampedFilterSize(const FloatSize&) const final;
    FloatSize filterShadowOffset(const GraphicsContext&, const FloatSize&) const final;
    void drawFilterImageBuffer(GraphicsContext&, ImageBuffer&, const FloatRect&) const final;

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
WEBCORE_EXPORT void installSkiaPaintBackend();
}
