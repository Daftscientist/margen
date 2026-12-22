/*
 * Copyright (C) 2007 Apple Inc. All rights reserved.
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

#pragma once

#include <WebCore/FloatSize.h>
#include <WebCore/ImageOrientation.h>
#include <WebCore/IntSize.h>
#include <WebCore/Path.h>
#include <WebCore/TextFlags.h>
#include <wtf/Forward.h>

#include <wtf/Platform.h>
#if PLATFORM(IOS_FAMILY)
#include <wtf/RetainPtr.h>
typedef struct CGImage *CGImageRef;
#elif PLATFORM(MAC)
#include <wtf/RetainPtr.h>
OBJC_CLASS NSImage;
#elif USE(CAIRO)
#if PLATFORM(WIN)
typedef struct HBITMAP__* HBITMAP;
#endif
#include "RefPtrCairo.h"
#elif USE(SKIA)
// Margen: the drag image is the drawing vocabulary's image handle, so the DOM names no Skia type; the Skia port's
// functions (platform/skia/DragImageSkia.cpp) read and make the Skia image through it. The DOM only passes the handle
// on, so it is declared here and not defined: the DOM does not depend on the drawing vocabulary.
#include <wtf/RefPtr.h>
#endif

namespace WebCore {

class Element;
class GraphicsClient;
class Image;
class NativeImage;
class TextIndicator;
class IntRect;
class Node;

#if PLATFORM(IOS_FAMILY)
typedef RetainPtr<CGImageRef> DragImageRef;
#elif PLATFORM(MAC)
typedef RetainPtr<NSImage> DragImageRef;
#elif USE(CAIRO) && PLATFORM(WIN)
typedef HBITMAP DragImageRef;
#elif USE(CAIRO)
typedef RefPtr<cairo_surface_t> DragImageRef;
#elif USE(SKIA)
typedef RefPtr<NativeImage> DragImageRef;
#else
typedef void* DragImageRef;
#endif

#if PLATFORM(COCOA)
inline constexpr float ColorSwatchCornerRadius = 4;
inline constexpr float ColorSwatchStrokeSize = 4;
inline constexpr float ColorSwatchWidth = 24;
#endif

IntSize dragImageSize(DragImageRef);

// These functions should be memory neutral, eg. if they return a newly allocated image,
// they should release the input image. As a corollary these methods don't guarantee
// the input image ref will still be valid after they have been called.
DragImageRef fitDragImageToMaxSize(DragImageRef, const IntSize& srcSize, const IntSize& dstSize);
DragImageRef scaleDragImage(DragImageRef, FloatSize scale);
DragImageRef platformAdjustDragImageForDeviceScaleFactor(DragImageRef, float deviceScaleFactor);
DragImageRef dissolveDragImageToFraction(DragImageRef, float delta);

DragImageRef createDragImageFromImage(Image*, ImageOrientation, GraphicsClient* = nullptr, float deviceScaleFactor = 1);
DragImageRef createDragImageIconForCachedImageFilename(const String&);

struct DragImageData {
    DragImageRef dragImageRef;
    RefPtr<TextIndicator> textIndicator;
};
DragImageRef createDragImageForColor(const Color&, const FloatRect&, float, Path&);

DragImageData createDragImageForLink(Element&, URL&, const String& label, float deviceScaleFactor);
void deleteDragImage(DragImageRef);

IntPoint dragOffsetForLinkDragImage(DragImageRef);
FloatPoint anchorPointForLinkDragImage(DragImageRef);

class DragImage final {
public:
    WEBCORE_EXPORT DragImage();
    explicit DragImage(DragImageRef);
    WEBCORE_EXPORT DragImage(DragImage&&);
    WEBCORE_EXPORT ~DragImage();

    // Margen: the members that copy or release the text indicator or the image handle are defined in DragImage.cpp, next to
    // the drawing code that defines both, so the DOM can hold a DragImage without the drawing vocabulary's definitions.
    WEBCORE_EXPORT DragImage(RefPtr<TextIndicator>, std::optional<Path>&& visiblePath);

    WEBCORE_EXPORT DragImage& operator=(DragImage&&);

    WEBCORE_EXPORT void setTextIndicator(const RefPtr<TextIndicator>);
    bool hasTextIndicator() const { return !!m_textIndicator; }
    WEBCORE_EXPORT const RefPtr<TextIndicator> textIndicator() const;

    void setVisiblePath(const Path& path) { m_visiblePath = path; }
    bool hasVisiblePath() const { return !!m_visiblePath; }
    const std::optional<Path>& visiblePath() const LIFETIME_BOUND { return m_visiblePath; }

    explicit operator bool() const { return !!m_dragImageRef; }
    WEBCORE_EXPORT DragImageRef get() const;

private:
    DragImageRef m_dragImageRef;
    RefPtr<TextIndicator> m_textIndicator;
    std::optional<Path> m_visiblePath;
};

}
