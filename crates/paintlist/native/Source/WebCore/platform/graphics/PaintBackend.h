// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <WebCore/GlyphBufferMembers.h>
#include <WebCore/PlatformExportMacros.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <wtf/Forward.h>
namespace WTF {
enum class Critical : bool;
}
namespace WebCore {
class ControlFactory;
class DestinationColorSpace;
class FilterEffect;
class FilterEffectApplier;
class FloatRect;
class FloatSize;
class Gradient;
class GraphicsContext;
class ImageBuffer;
class IntSize;
class NativeImage;
class PaintFont;
class PathImpl;
class PathStream;
class PreparedGlyphRun;
class SerializedImageBuffer;
struct ConstPixelBufferConversionView;
struct DecodedFrame;
struct GainMap;
struct ImageBufferCreationContext;
struct ImageBufferFormat;
struct PixelBufferConversionView;
enum class FilterRenderingMode : uint8_t;
enum class FontSmoothingMode : uint8_t;
enum class RenderingMode : uint8_t;
enum class RenderingPurpose : uint8_t;
// The painting backend (G6): the operations whose implementation depends on the rasteriser. Compositing layers are not painting and have no
// operation here: GraphicsLayer::create and GraphicsLayerFactory, on the compositing side, create them (see docs/plans/paintlist.md).
class PaintBackend {
public:
    virtual ~PaintBackend() = default;

    virtual RefPtr<ImageBuffer> createImageBuffer(const FloatSize&, RenderingMode, RenderingPurpose, float, const DestinationColorSpace&, ImageBufferFormat, const ImageBufferCreationContext&) = 0;
    // Always non-null: core/no-GPU paths retain the buffer in a neutral wrapper.
    virtual std::unique_ptr<SerializedImageBuffer> serialize(ImageBuffer&) = 0;
    virtual Ref<PathImpl> createPlatformPathImpl() = 0;
    virtual Ref<PathImpl> createPlatformPathImpl(const PathStream&) = 0;
    virtual void fillGradient(Gradient&, GraphicsContext&, const FloatRect&) = 0;
    virtual std::unique_ptr<FilterEffectApplier> createFilterEffectApplier(const FilterEffect&, FilterRenderingMode) = 0;
    virtual Ref<PreparedGlyphRun> prepareGlyphRun(const PaintFont&, std::span<const GlyphBufferGlyph>, std::span<const GlyphBufferAdvance>, FontSmoothingMode) = 0;
    virtual Ref<ControlFactory> createControlFactory() = 0;
    // Wraps a decoded image frame (imgcodec) in an image this backend can draw, without copying the pixels: the image keeps a
    // reference to the frame's pixel storage. The gain map, if any, is attached as given. Returns null when the backend has no
    // image representation for it.
    virtual RefPtr<NativeImage> createNativeImage(DecodedFrame&&, std::optional<GainMap>&&) = 0;
    // A rasteriser's fast path for pixel conversion (for Skia: SkPixmap, which also converts between color spaces). Returns false when the
    // backend has none for these formats; convertImagePixels() then uses its portable loops.
    virtual bool convertImagePixels(const ConstPixelBufferConversionView& source, const PixelBufferConversionView& destination, const IntSize&) = 0;
    // Drops the backend's own caches when the process is asked to release memory (page/MemoryRelease.cpp, through
    // releaseBackendMemory below). A backend without caches of its own keeps the default, which does nothing.
    virtual void releaseMemory(WTF::Critical) { }
};
// G3 Z2 (L2): paths and filter effect appliers for a consumer that has no rasteriser (the isolated crates' tests, a tool that builds paths). With a backend installed they are
// its; without one, a path is a PathStream (geometry only: the platform queries answer from the stream or false, exactly what the null backend answers) and a filter
// effect has no applier. They never abort, unlike paintBackend(), which Path and FilterEffect therefore do not call: a crate that links them runs without installing a
// backend, and linking them drags no GraphicsContext, ImageBuffer or Skia in (the null backend's implementation does).
WEBCORE_EXPORT Ref<PathImpl> createBackendPathImpl();
WEBCORE_EXPORT Ref<PathImpl> createBackendPathImpl(const PathStream&);
WEBCORE_EXPORT std::unique_ptr<FilterEffectApplier> createBackendFilterEffectApplier(const FilterEffect&, FilterRenderingMode);
// The installed backend's pixel conversion fast path; false when no backend is installed or it has none for these formats.
WEBCORE_EXPORT bool convertImagePixelsWithBackend(const ConstPixelBufferConversionView& source, const PixelBufferConversionView& destination, const IntSize&);
// Memory release for the page runtime (MemoryRelease.cpp): the installed backend's releaseMemory, or nothing without a backend, so
// releasing memory never aborts and the page runtime names no rasteriser (the Skia body lives in SkiaPaintBackend).
WEBCORE_EXPORT void releaseBackendMemory(WTF::Critical);
// Plumbing checks only: removes the installed backend (the check puts it back with installPaintBackend()) so the no-rasteriser paths above can be run in the integrated engine.
WEBCORE_EXPORT std::unique_ptr<PaintBackend> uninstallPaintBackendForTesting();
// Neutral, no-copy serialization with the legacy clone/memoryCost/restore semantics.
WEBCORE_EXPORT std::unique_ptr<SerializedImageBuffer> serializeImageBufferWithoutCopy(ImageBuffer&);
// Process-lifetime ownership. Reinstallation is permitted only for the same object.
WEBCORE_EXPORT void installPaintBackend(std::unique_ptr<PaintBackend>&&);
WEBCORE_EXPORT PaintBackend& paintBackend();
// Whether a backend is installed: a consumer that would install the null backend only when no other is there asks this first.
WEBCORE_EXPORT bool hasPaintBackend();
}
