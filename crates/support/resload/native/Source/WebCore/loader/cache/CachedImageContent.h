// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/ImageOrientation.h>
#include <WebCore/ImageTypes.h>
#include <optional>
#include <utility>
#include <wtf/CompletionHandler.h>
#include <wtf/Forward.h>
#include <wtf/RefCounted.h>

namespace WebCore {

class Document;
class FloatSize;
class FragmentedSharedBuffer;
class Image;
class ImageObserver;
class SVGDocument;

// What the encoded bytes of a CachedImage become: a drawable image (a bitmap, an SVG document, ...).
//
// CachedImage is resource bookkeeping: it keeps the bytes, the state of the load, its clients and the memory cache's
// accounting, and it belongs with the loader. The drawable images (Image and its subclasses, the decoders behind them)
// are the paint layer, above the loader, so CachedImage cannot name them. The image layer implements this interface
// around one of its Images and installs a CachedImageContentProvider that creates it. Each operation is the Image
// member of the same name.
//
// Without a provider a CachedImage has no content: it still loads, keeps and accounts for its bytes, and reports the
// state of the load, but its image is never created, as for an image whose decoding has not produced anything yet
// (no image, an empty size).
class CachedImageContent : public RefCounted<CachedImageContent> {
public:
    virtual ~CachedImageContent() = default;

    // The drawable image itself, for the layers above that draw it.
    virtual Image& image() const = 0;

    virtual EncodedDataStatus setData(RefPtr<FragmentedSharedBuffer>&&, bool allDataReceived) = 0;
    virtual bool tryReplaceData(Ref<FragmentedSharedBuffer>&&) = 0;
    // Image::setImageObserver(nullptr): the image no longer reports to the cached images that shared it.
    virtual void clearImageObserver() = 0;

    virtual bool isNull() const = 0;
    virtual bool isBitmapImage() const = 0;
    virtual bool isSVGImage() const = 0;
    virtual bool drawsSVGImage() const = 0;
    virtual bool isAnimated() const = 0;
    // Whether the frame the image shows now has all its data.
    virtual bool currentFrameIsComplete() const = 0;

    virtual bool usesContainerSize() const = 0;
    virtual void setContainerSize(const FloatSize&) = 0;
    virtual bool hasNaturalAspectRatio() const = 0;
    virtual bool hasIntrinsicWidth() const = 0;
    // An SVG image that gives neither a width, a height nor a ratio.
    virtual bool isDimensionless() const = 0;
    virtual bool hasRelativeWidth() const = 0;
    virtual bool hasRelativeHeight() const = 0;
    virtual FloatSize size(ImageOrientation) const = 0;
    virtual void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio) = 0;
    virtual bool hasHDRContent() const = 0;
    virtual URL sourceURL() const = 0;
    // Drawing the image would taint a canvas: an SVG image whose document draws a cross-origin image.
    virtual bool renderingTaintsOrigin() const = 0;
    // The animation override of this image (the accessibility animation control); unset follows the page's setting.
    virtual std::optional<bool> allowsAnimation() const = 0;
    virtual void setAllowsAnimation(std::optional<bool>) = 0;
    // The document of an SVG image; null for other images.
    virtual SVGDocument* svgDocument() const = 0;
    // Calls the handler once an SVG image's own subresources have loaded, and at once for other images.
    virtual void subresourcesAreFinished(Document*, CompletionHandler<void()>&&) = 0;

    virtual void startAnimationAsynchronously() = 0;
    virtual void scheduleStartAnimation() = 0;
    virtual void stopAnimation() = 0;
    virtual void resumeAnimation() = 0;
    virtual void resetAnimation() = 0;
    // BitmapImage::stopDecodingWorkQueue; images that do not decode asynchronously have nothing to stop.
    virtual void stopDecodingWorkQueue() = 0;
    virtual void destroyDecodedData(bool destroyAll = true) = 0;
    // Whether this content holds the only reference to the image (Image::hasOneRef()): nothing that drew it keeps it.
    virtual bool holdsOnlyReferenceToImage() const = 0;

protected:
    CachedImageContent() = default;
};

// The image layer's side of CachedImage: creates the content for a cached image's bytes, and gives the images every
// cached image shares. Installed once, by the program that links the image layer (in the engine, the page runtime,
// next to Image::setSVGImageCreator).
class CachedImageContentProvider {
public:
    virtual ~CachedImageContentProvider() = default;

    // Image::create(observer): the content for the bytes whose type and URL the observer reports, reporting its changes
    // to the observer. Null when the image layer has no image for that type.
    virtual RefPtr<CachedImageContent> createContent(ImageObserver&) = 0;
    // Image::nullImage(): the empty image a cached image draws while it has no content.
    virtual Image& nullImage() = 0;
    // The broken-image icon at the resolution closest to the device scale factor, and that resolution. The images live
    // as long as the program.
    virtual std::pair<Image*, float> brokenImage(float deviceScaleFactor) = 0;
    // The size of that icon in CSS pixels.
    virtual FloatSize brokenImageSize(float deviceScaleFactor) = 0;
    // Image::systemAllowsAnimationControls().
    virtual bool systemAllowsAnimationControls() const = 0;

    WEBCORE_EXPORT static void install(CachedImageContentProvider*);
    // The installed provider, or null.
    static CachedImageContentProvider* installed();
};

} // namespace WebCore
