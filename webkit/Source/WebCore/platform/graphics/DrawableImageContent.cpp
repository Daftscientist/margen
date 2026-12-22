// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "DrawableImageContent.h"

#include "BitmapImage.h"
#include "CachedImageContent.h"
#include "Image.h"
#include "ImageAdapter.h"
#include "ImageObserver.h"
#include "SharedBuffer.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

namespace {

// A CachedImage's content as the image layer draws it: one Image, created from the bytes by Image::create. Every
// operation is the Image's own.
class DrawableImageContent final : public CachedImageContent {
public:
    static Ref<DrawableImageContent> create(Ref<Image>&& image) { return adoptRef(*new DrawableImageContent(WTF::move(image))); }

    Image& image() const final { return m_image.get(); }

    EncodedDataStatus setData(RefPtr<FragmentedSharedBuffer>&& data, bool allDataReceived) final { return m_image->setData(WTF::move(data), allDataReceived); }
    bool tryReplaceData(Ref<FragmentedSharedBuffer>&& data) final { return m_image->tryReplaceData(WTF::move(data)); }
    void clearImageObserver() final { m_image->setImageObserver(nullptr); }

    bool isNull() const final { return m_image->isNull(); }
    bool isBitmapImage() const final { return m_image->isBitmapImage(); }
    bool isSVGImage() const final { return m_image->isSVGImage(); }
    bool drawsSVGImage() const final { return m_image->drawsSVGImage(); }
    bool isAnimated() const final { return m_image->isAnimated(); }
    bool currentFrameIsComplete() const final { return m_image->currentFrameIsComplete(); }

    bool usesContainerSize() const final { return m_image->usesContainerSize(); }
    void setContainerSize(const FloatSize& size) final { m_image->setContainerSize(size); }
    bool hasNaturalAspectRatio() const final { return m_image->hasNaturalAspectRatio(); }
    bool hasIntrinsicWidth() const final { return m_image->hasIntrinsicWidth(); }
    bool isDimensionless() const final { return m_image->isDimensionless(); }
    bool hasRelativeWidth() const final { return m_image->hasRelativeWidth(); }
    bool hasRelativeHeight() const final { return m_image->hasRelativeHeight(); }
    FloatSize size(ImageOrientation orientation) const final { return m_image->size(orientation); }
    void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio) final { m_image->computeIntrinsicDimensions(intrinsicWidth, intrinsicHeight, intrinsicRatio); }
    bool hasHDRContent() const final { return m_image->hasHDRContent(); }
    URL sourceURL() const final { return m_image->sourceURL(); }
    bool renderingTaintsOrigin() const final { return m_image->renderingTaintsOrigin(); }
    std::optional<bool> allowsAnimation() const final { return m_image->allowsAnimation(); }
    void setAllowsAnimation(std::optional<bool> allowsAnimation) final { m_image->setAllowsAnimation(allowsAnimation); }
    SVGDocument* svgDocument() const final { return m_image->svgDocument(); }
    void subresourcesAreFinished(Document* document, CompletionHandler<void()>&& completionHandler) final { m_image->subresourcesAreFinished(document, WTF::move(completionHandler)); }

    void startAnimationAsynchronously() final { m_image->startAnimationAsynchronously(); }
    void scheduleStartAnimation() final { m_image->scheduleStartAnimation(); }
    void stopAnimation() final { m_image->stopAnimation(); }
    void resumeAnimation() final { m_image->resumeAnimation(); }
    void resetAnimation() final { m_image->resetAnimation(); }
    void stopDecodingWorkQueue() final
    {
        if (RefPtr bitmapImage = dynamicDowncast<BitmapImage>(m_image.get()))
            bitmapImage->stopDecodingWorkQueue();
    }
    void destroyDecodedData(bool destroyAll) final { m_image->destroyDecodedData(destroyAll); }
    bool holdsOnlyReferenceToImage() const final { return m_image->hasOneRef(); }

private:
    explicit DrawableImageContent(Ref<Image>&& image)
        : m_image(WTF::move(image))
    {
    }

    const Ref<Image> m_image;
};

class DrawableImageContentProvider final : public CachedImageContentProvider {
public:
    RefPtr<CachedImageContent> createContent(ImageObserver& observer) final
    {
        RefPtr image = Image::create(observer);
        if (!image)
            return nullptr;
        return DrawableImageContent::create(image.releaseNonNull());
    }

    Image& nullImage() final { return Image::nullImage(); }

    // Moved unchanged from CachedImage::brokenImage.
    std::pair<Image*, float> brokenImage(float deviceScaleFactor) final
    {
        if (deviceScaleFactor >= 3) {
            static NeverDestroyed<Image*> brokenImageVeryHiRes(&ImageAdapter::loadPlatformResource("missingImage@3x").leakRef());
            return { brokenImageVeryHiRes.get(), 3 };
        }

        if (deviceScaleFactor >= 2) {
            static NeverDestroyed<Image*> brokenImageHiRes(&ImageAdapter::loadPlatformResource("missingImage@2x").leakRef());
            return { brokenImageHiRes.get(), 2 };
        }

        static NeverDestroyed<Image*> brokenImageLoRes(&ImageAdapter::loadPlatformResource("missingImage").leakRef());
        return { brokenImageLoRes.get(), 1 };
    }

    FloatSize brokenImageSize(float deviceScaleFactor) final
    {
        auto [image, imageScaleFactor] = brokenImage(deviceScaleFactor);
        auto size = image->size();
        size.scale(1 / imageScaleFactor);
        return size;
    }

    bool systemAllowsAnimationControls() const final { return Image::systemAllowsAnimationControls(); }
};

} // namespace

void installDrawableImageContent()
{
    static NeverDestroyed<DrawableImageContentProvider> provider;
    CachedImageContentProvider::install(&provider.get());
}

} // namespace WebCore
