/*
 * Copyright (C) 2012 Adobe Systems Incorporated. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
 * OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "ImageAlpha.h"

#include "GraphicsContext.h"
#include "Image.h"
#include "ImageBuffer.h"
#include "PixelBuffer.h"

namespace WebCore {

Vector<uint8_t> alphaOfImage(Image* image, const IntSize& size)
{
    // FIXME (149420): This buffer should not be unconditionally unaccelerated.
    RefPtr imageBuffer = ImageBuffer::create(size, RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, 1, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!imageBuffer)
        return { };
    if (image)
        imageBuffer->context().drawImage(*image, IntRect({ }, size));

    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    RefPtr pixelBuffer = imageBuffer->getPixelBuffer(format, { { }, size });
    // The buffer is null when the size of the data overflows (rdar://problem/61793884).
    constexpr size_t bytesPerPixel = 4;
    constexpr size_t alphaOffset = 3;
    size_t pixelCount = static_cast<size_t>(size.width()) * size.height();
    if (!pixelBuffer || pixelBuffer->bytes().size() != pixelCount * bytesPerPixel)
        return { };
    return Vector<uint8_t>(pixelCount, [&](size_t i) {
        return pixelBuffer->item(i * bytesPerPixel + alphaOffset);
    });
}

} // namespace WebCore
