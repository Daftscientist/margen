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
class SkImage;
class SkSurface;
namespace WebCore {
class Color;
class DestinationColorSpace;
class FloatSize;
class GLFence;
class ImageBuffer;
class SerializedImageBuffer;
struct ImageBufferCreationContext;
struct ImageBufferFormat;
enum class RenderingMode : uint8_t;
enum class RenderingPurpose : uint8_t;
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
    virtual std::optional<Color> readPixelOfTextureImage(const SkImage&, GrDirectContext*) = 0;
};
WEBCORE_EXPORT void installSkiaGPUBridge(std::unique_ptr<SkiaGPUBridge>&&);
WEBCORE_EXPORT SkiaGPUBridge* skiaGPUBridge();
}
