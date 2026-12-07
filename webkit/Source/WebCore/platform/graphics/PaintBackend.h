// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <WebCore/GlyphBufferMembers.h>
#include <WebCore/PlatformExportMacros.h>
#include <cstdint>
#include <memory>
#include <span>
#include <wtf/Forward.h>
namespace WebCore {
class ControlFactory;
class DestinationColorSpace;
class FilterEffect;
class FilterEffectApplier;
class FloatRect;
class FloatSize;
class Gradient;
class GraphicsContext;
class GraphicsLayer;
class GraphicsLayerClient;
class ImageBuffer;
class PaintFont;
class PathImpl;
class PathStream;
class PreparedGlyphRun;
class SerializedImageBuffer;
struct ImageBufferCreationContext;
struct ImageBufferFormat;
enum class FilterRenderingMode : uint8_t;
enum class FontSmoothingMode : uint8_t;
enum class GraphicsLayerType : uint8_t;
enum class RenderingMode : uint8_t;
enum class RenderingPurpose : uint8_t;
class PaintBackend {
public:
    virtual ~PaintBackend() = default;

    // Filter graph paint operations. Keep backend policy and buffer drawing out of the graph model.
    virtual bool filterSizeNeedsClamping(const FloatSize&) const = 0;
    virtual FloatSize clampedFilterSize(const FloatSize&) const = 0;
    virtual FloatSize filterShadowOffset(const GraphicsContext&, const FloatSize&) const = 0;
    virtual void drawFilterImageBuffer(GraphicsContext&, ImageBuffer&, const FloatRect&) const = 0;

    virtual RefPtr<ImageBuffer> createImageBuffer(const FloatSize&, RenderingMode, RenderingPurpose, float, const DestinationColorSpace&, ImageBufferFormat, const ImageBufferCreationContext&) = 0;
    // Always non-null: core/no-GPU paths retain the buffer in a neutral wrapper.
    virtual std::unique_ptr<SerializedImageBuffer> serialize(ImageBuffer&) = 0;
    virtual Ref<PathImpl> createPlatformPathImpl() = 0;
    virtual Ref<PathImpl> createPlatformPathImpl(const PathStream&) = 0;
    virtual void fillGradient(Gradient&, GraphicsContext&, const FloatRect&) = 0;
    virtual std::unique_ptr<FilterEffectApplier> createFilterEffectApplier(const FilterEffect&, FilterRenderingMode) = 0;
    virtual Ref<PreparedGlyphRun> prepareGlyphRun(const PaintFont&, std::span<const GlyphBufferGlyph>, std::span<const GlyphBufferAdvance>, FontSmoothingMode) = 0;
    virtual Ref<GraphicsLayer> createGraphicsLayer(GraphicsLayerType, GraphicsLayerClient&) = 0;
    virtual Ref<ControlFactory> createControlFactory() = 0;
};
// Neutral, no-copy serialization with the legacy clone/memoryCost/restore semantics.
WEBCORE_EXPORT std::unique_ptr<SerializedImageBuffer> serializeImageBufferWithoutCopy(ImageBuffer&);
// Process-lifetime ownership. Reinstallation is permitted only for the same object.
WEBCORE_EXPORT void installPaintBackend(std::unique_ptr<PaintBackend>&&);
WEBCORE_EXPORT PaintBackend& paintBackend();
}
