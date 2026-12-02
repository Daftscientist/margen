// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <WebCore/PlatformExportMacros.h>
#include <wtf/Compiler.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkRefCnt.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END
#include <wtf/Forward.h>
class GrDirectContext;
class GrContextThreadSafeProxy;
class SkData;
class SkImage;
struct SkSamplingOptions;
class SkSurface;
namespace WebCore {
class Color;
class DestinationColorSpace;
class FloatRect;
class FloatSize;
class NativeImage;
class GLFence;
class ImageBuffer;
class SerializedImageBuffer;
struct ImageBufferCreationContext;
struct ImageBufferFormat;
enum class RenderingMode : uint8_t;
enum class RenderingPurpose : uint8_t;
// Without a bridge, core uses the existing raster encoding/pattern branches;
// texture-backed inputs are unsupported (empty encoded data / no tile shader).
// Implemented and installed by the optional GPU module (P8). Raster owns no GPU headers.
class SkiaGPUBridge {
public:
    virtual ~SkiaGPUBridge() = default;
    virtual bool makeContextCurrentIfNeeded(RenderingMode) = 0;
    virtual sk_sp<SkImage> imageForCurrentThread(const sk_sp<SkImage>&, RenderingMode) = 0;
    virtual sk_sp<SkImage> rewrapImageForContext(GrDirectContext*, const SkImage&) = 0;
    virtual sk_sp<SkImage> createPromiseImageIfNeeded(const sk_sp<SkImage>&, const sk_sp<GrContextThreadSafeProxy>&) = 0;
    virtual std::unique_ptr<GLFence> flushAndSubmitImageWithFence(GrDirectContext*, const sk_sp<SkImage>&) = 0;
    virtual RefPtr<ImageBuffer> createAcceleratedImageBuffer(const FloatSize&, float, const DestinationColorSpace&, ImageBufferFormat, RenderingPurpose, const ImageBufferCreationContext&) = 0;
    virtual std::unique_ptr<SerializedImageBuffer> serialize(ImageBuffer&) = 0;
    // ImageUtilitiesSkia's Ganesh JPEG/WebP/PNG path, with identical MIME/quality
    // handling. Null on context/encoding failure or unsupported MIME type.
    virtual sk_sp<SkData> encodeAcceleratedImage(const NativeImage&, const String& mimeType, std::optional<double> quality) = 0;
    // GraphicsContextSkia's texture-backed pattern branch: enclosing integer tile
    // and spacing bounds, strict source clipping, snapshot, then optional promise.
    // Null on surface creation failure; the caller leaves the fill shader unchanged.
    // tileContext is cleared on failure and otherwise belongs to the tile surface's
    // GPU context. With no proxy, create the repeating shader first, then pass the
    // returned image and tileContext to flushAndSubmitImageWithFence and retain
    // that image with its fence, exactly as trackAcceleratedRenderingFenceIfNeeded.
    // With a proxy, return the promise image and do not create a rendering fence.
    virtual sk_sp<SkImage> createAcceleratedPatternTile(const sk_sp<SkImage>&, const FloatRect& tileRect, const FloatRect& tileWithSpacing, const SkSamplingOptions&, const sk_sp<GrContextThreadSafeProxy>&, GrDirectContext*& tileContext) = 0;
    virtual std::optional<Color> readPixelOfTextureImage(const SkImage&, GrDirectContext*) = 0;
};
WEBCORE_EXPORT void installSkiaGPUBridge(std::unique_ptr<SkiaGPUBridge>&&);
WEBCORE_EXPORT SkiaGPUBridge* skiaGPUBridge();
}
