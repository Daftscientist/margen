// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The C functions behind pixpaint's Rust API: installing the Skia paint backend, raster surfaces (an unaccelerated
// Skia image buffer and its GraphicsContextSkia) with their pixels read back, and drawable images made by the backend.
//
// Everything here is the engine's own code path: a surface is what ImageBuffer::create returns with the Skia backend
// installed, its pixels come from ImageBuffer::getPixelBuffer, and an image is what the backend makes of a decoded
// frame (PaintBackend::createNativeImage), as for an image the engine decoded itself.
//
// The Rust side makes every call on the engine thread.
#include "config.h"
#include "DecodedFrame.h"
#include "DestinationColorSpace.h"
#include "FloatSize.h"
#include "GainMap.h"
#include "GraphicsContext.h"
#include "ImageBuffer.h"
#include "IntRect.h"
#include "NativeImage.h"
#include "PaintBackend.h"
#include "PixelBuffer.h"
#include "PixelBufferFormat.h"
#include "SharedBuffer.h"
#include "SkiaPaintBackend.h"
#include <cstring>
#include <span>

// The surface handle of margen/pixpaint.h is the engine's ImageBuffer.
#define MARGEN_PIXPAINT_HANDLE_TYPES
typedef WebCore::ImageBuffer margen_pixpaint_surface;
#include <margen/pixpaint.h>

// Every C function defined here is declared in margen/pixpaint.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

extern "C" {

// Installs the Skia backend, unless another backend (such as paintlist's null backend) was installed first, which the
// registry keeps for the life of the process: then nothing changes and the answer is false. Installing it again is a
// no-op. The backend also installs itself when the program starts (SkiaPaintBackend.cpp), so this call is what keeps
// the linker from leaving the backend out of a program that never names it otherwise.
bool margen_pixpaint_install()
{
    if (hasPaintBackend() && !isSkiaPaintBackendInstalled())
        return false;
    installSkiaPaintBackend();
    return true;
}

bool margen_pixpaint_is_installed()
{
    return isSkiaPaintBackendInstalled();
}

// A raster surface of width x height pixels in sRGB: an unaccelerated image buffer, made by the installed backend
// (the Skia one), cleared to transparent black. Null when the size is empty or too large for a buffer. Comes with one
// reference, which margen_pixpaint_surface_free() drops.
ImageBuffer* margen_pixpaint_surface_new(uint32_t width, uint32_t height)
{
    RefPtr buffer = ImageBuffer::create(FloatSize(width, height), RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, 1, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!buffer)
        return nullptr;
    return buffer.leakRef();
}

void margen_pixpaint_surface_free(ImageBuffer* buffer)
{
    // Unbalanced saves would trip the context's check that every save was restored.
    auto& context = buffer->context();
    while (context.stackSize())
        context.restore();
    buffer->deref();
}

margen_paintlist_context* margen_pixpaint_surface_context(ImageBuffer* buffer)
{
    // paintlist's handle for a graphics context is the engine's GraphicsContext.
    return reinterpret_cast<margen_paintlist_context*>(&buffer->context());
}

// Copies the surface's pixels into rgba, rows top to bottom with no padding, 4 bytes each in the order red, green,
// blue, alpha, unpremultiplied, in sRGB. False, with nothing written, when length is not exactly that size.
bool margen_pixpaint_surface_read_rgba(const ImageBuffer* buffer, uint8_t* rgba, size_t length)
{
    auto size = buffer->backendSize();
    if (length != static_cast<size_t>(size.width()) * size.height() * 4)
        return false;
    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    RefPtr pixels = buffer->getPixelBuffer(format, IntRect(IntPoint(), size));
    if (!pixels || pixels->bytes().size() != length)
        return false;
    std::memcpy(rgba, pixels->bytes().data(), length);
    return true;
}

void margen_pixpaint_surface_size(const ImageBuffer* buffer, uint32_t* width, uint32_t* height)
{
    auto size = buffer->backendSize();
    *width = size.width();
    *height = size.height();
}

// An image the installed backend can draw, made from width x height pixels in sRGB, 4 bytes each in the order blue,
// green, red, alpha (an image decoder's layout): the pixels are copied into a decoded frame, which the backend wraps
// as it wraps the frames the engine decodes. Null when bgra is not exactly that long or the backend has no image for
// it. Comes with one reference, which the Rust side's paintlist::Image owns.
margen_paintlist_image* margen_pixpaint_image_new(uint32_t width, uint32_t height, const uint8_t* bgra, size_t length, bool premultiplied)
{
    if (!width || !height || length != static_cast<size_t>(width) * height * 4)
        return nullptr;
    Vector<uint8_t> pixels(std::span { bgra, length });
    DecodedFrame frame { DataSegment::create(WTF::move(pixels)), IntSize(width, height), premultiplied };
    RefPtr image = paintBackend().createNativeImage(WTF::move(frame), std::nullopt);
    if (!image)
        return nullptr;
    // paintlist's handle for a drawable image is the engine's NativeImage.
    return reinterpret_cast<margen_paintlist_image*>(image.leakRef());
}

} // extern "C"
