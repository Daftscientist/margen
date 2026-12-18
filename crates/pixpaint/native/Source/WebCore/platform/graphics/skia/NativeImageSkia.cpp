/*
 * Copyright (C) 2024 Igalia S.L.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "NativeImage.h"

#if USE(SKIA)
#include "Color.h"
#include "DestinationColorSpace.h"
#include "GraphicsContextSkia.h"
#include "IntSize.h"
#include "NativeImageBackend.h"
#include "PlatformImage.h"
#include "SkiaConversions.h"
#if USE(MARGEN_GPU)
#include "GLContext.h"
#include "PlatformDisplay.h"
#endif
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN // GLib/Win ports
#include <skia/core/SkColorSpace.h>
#include <skia/core/SkPixmap.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

namespace {

// The Skia half of a NativeImage: the SkImage, and the GPU context that owns it when it is texture backed. NativeImage (paintlist)
// asks it for its size, alpha, colour space and solid colour; the Skia code reads the SkImage through NativeImage::platformImage().
class SkiaNativeImageBackend final : public NativeImageBackend {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(SkiaNativeImageBackend);
public:
    SkiaNativeImageBackend(PlatformImagePtr&& image, GrDirectContext* grContext)
        : m_image(WTF::move(image))
        , m_grContext(grContext)
    {
        ASSERT(!m_image->isTextureBacked() || m_grContext);
    }

    const PlatformImagePtr& image() const { return m_image; }

    bool holdsPlatformImage() const final { return true; }

    IntSize size() const final
    {
        return m_image ? IntSize(m_image->width(), m_image->height()) : IntSize();
    }

    bool hasAlpha() const final
    {
        switch (m_image->imageInfo().alphaType()) {
        case kUnknown_SkAlphaType:
        case kOpaque_SkAlphaType:
            return false;
        case kPremul_SkAlphaType:
        case kUnpremul_SkAlphaType:
            return true;
        }
        return false;
    }

    DestinationColorSpace colorSpace() const final
    {
        if (auto colorSpace = m_image->refColorSpace())
            return destinationColorSpace(colorSpace.get());
        // No color space means the default - SRGB.
        return DestinationColorSpace::SRGB();
    }

    std::optional<Color> singlePixelSolidColor() const final
    {
        if (size() != IntSize(1, 1))
            return std::nullopt;

#if USE(MARGEN_GPU)
        if (m_image->isTextureBacked()) {
            if (!PlatformDisplay::sharedDisplay().skiaGLContext()->makeContextCurrent())
                return std::nullopt;

            ASSERT(m_grContext);
            const auto& imageInfo = m_image->imageInfo();
            uint32_t pixel;
            SkPixmap pixmap(imageInfo, &pixel, imageInfo.minRowBytes());
            if (!m_image->readPixels(m_grContext, pixmap, 0, 0))
                return std::nullopt;

            return colorFromSkColor(pixmap.getColor(0, 0));
        }
#endif

        SkPixmap pixmap;
        if (!m_image->peekPixels(&pixmap))
            return std::nullopt;

        return colorFromSkColor(pixmap.getColor(0, 0));
    }

    size_t sizeInBytes() const final { return size().area() * sizeof(uint32_t); }

    uint64_t uniqueID() const final
    {
        return m_image ? m_image->uniqueID() : 0;
    }

    Headroom headroom() const final { return Headroom::None; }

    void clearSubimages() final { }

private:
    PlatformImagePtr m_image;
    GrDirectContext* m_grContext { nullptr };
};

} // namespace

RefPtr<NativeImage> NativeImage::create(PlatformImagePtr&& platformImage, std::optional<GainMap>&& gainMap, GrDirectContext* grContext)
{
    if (!platformImage)
        return nullptr;
    return create(makeUnique<SkiaNativeImageBackend>(WTF::move(platformImage), grContext), WTF::move(gainMap), grContext);
}

RefPtr<NativeImage> NativeImage::create(PlatformImagePtr&& platformImage, GrDirectContext* grContext)
{
    return create(WTF::move(platformImage), std::nullopt, grContext);
}

RefPtr<NativeImage> NativeImage::createTransient(PlatformImagePtr&& platformImage, GrDirectContext* grContext)
{
    return create(WTF::move(platformImage), grContext);
}

const PlatformImagePtr& NativeImage::platformImage() const
{
    if (!m_backend->holdsPlatformImage()) {
        static NeverDestroyed<PlatformImagePtr> noImage;
        return noImage.get();
    }
    return static_cast<const SkiaNativeImageBackend&>(*m_backend).image();
}

void NativeImage::replacePlatformImage(PlatformImagePtr&& platformImage) const
{
    ASSERT(platformImage);
    m_backend = makeUnique<SkiaNativeImageBackend>(WTF::move(platformImage), m_grContext);
    computeHeadroom();
}

} // namespace WebCore

#endif // USE(SKIA)
