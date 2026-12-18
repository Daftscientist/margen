/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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
#include "ImageAdapter.h"

#include "BitmapImage.h"
#include "Image.h"
#include "SharedBuffer.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

// Image's adapter (declared in Image.h, in the paint crate), defined here so that the drawing vocabulary does not depend on
// the platform image conversions.
ImageAdapter& Image::adapter()
{
    if (!m_adapter)
        m_adapter = { new ImageAdapter(*this), [](ImageAdapter* adapter) { delete adapter; } };
    return *m_adapter;
}

void Image::invalidateAdapter()
{
    if (!m_adapter)
        return;
    m_adapter->invalidate();
}


WTF_MAKE_TZONE_ALLOCATED_IMPL(ImageAdapter);

static ImageAdapter::PlatformResourceProvider& platformResourceProvider()
{
    static NeverDestroyed<ImageAdapter::PlatformResourceProvider> provider;
    return provider.get();
}

void ImageAdapter::setPlatformResourceProvider(PlatformResourceProvider&& provider)
{
    platformResourceProvider() = WTF::move(provider);
}

#if !PLATFORM(COCOA) && !PLATFORM(WIN)
Ref<Image> ImageAdapter::loadPlatformResource(const char* name)
{
    auto image = BitmapImage::create();
    auto& provider = platformResourceProvider();
    if (!provider) {
        // Not silent: a missing provider usually means the program forgot installEmbeddedPlatformResources() (or the
        // linker dropped the file whose static initialiser installs it), and every built-in image would be blank.
        WTFLogAlways("WARNING: no platform resource provider installed; built-in image '%s' is empty", name);
        return image;
    }
    if (RefPtr data = provider(name))
        image->setData(WTF::move(data), true);
    return image;
}

void ImageAdapter::invalidate()
{
}
#endif // !PLATFORM(COCOA) && !PLATFORM(WIN)

RefPtr<NativeImage> ImageAdapter::nativeImageOfSize(const IntSize& size)
{
    unsigned count = protect(image())->frameCount();

    for (unsigned i = 0; i < count; ++i) {
        RefPtr nativeImage = protect(image())->nativeImageAtIndex(i);
        if (nativeImage && nativeImage->size() == size)
            return nativeImage;
    }

    // Fallback to the first frame image if we can't find the right size
    return protect(image())->nativeImageAtIndex(0);
}

Vector<Ref<NativeImage>> ImageAdapter::allNativeImages()
{
    Vector<Ref<NativeImage>> nativeImages;
    unsigned count = protect(image())->frameCount();

    for (unsigned i = 0; i < count; ++i) {
        if (RefPtr nativeImage = protect(image())->nativeImageAtIndex(i))
            nativeImages.append(nativeImage.releaseNonNull());
    }

    return nativeImages;
}

} // namespace WebCore
