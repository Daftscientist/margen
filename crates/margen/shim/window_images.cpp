// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The size of an image a window has loaded. WebKit's image resource (CachedImage, in resload) leaves what its bytes mean to
// a layer above, because in a browser that is a drawable image. A window draws nothing: layout needs the natural size
// of an image, and its element whether the bytes are an image at all, which decides between the load event and the error
// event. So this file reads the size with imgcodec's decoders and forgets the decoder again, and reads the root element of
// an SVG file.
#include "config.h"

#include "window_state.h"

#include "CachedImageContent.h"
#include "ImageDecoder.h"
#include "ImageObserver.h"
#include "SVGElementTypeHelpers.h"
#include "SVGLengthValue.h"
#include "SVGSVGElement.h"
#include "Settings.h"
#include "SharedBuffer.h"
#include "TextResourceDecoder.h"
#include "XMLDocument.h"
#include <wtf/NeverDestroyed.h>

using namespace WebCore;

namespace {

// What an image contributes to layout. A length an SVG file leaves out is zero in `intrinsic`.
struct ImageSize {
    FloatSize natural;
    FloatSize intrinsic;
    FloatSize ratio;
    bool hasIntrinsicWidth { true };
    bool hasIntrinsicHeight { true };
    ImageOrientation orientation { ImageOrientation::Orientation::None };
};

std::optional<ImageSize> bitmapSize(FragmentedSharedBuffer& data, const String& mimeType)
{
    RefPtr decoder = ImageDecoder::create(data, mimeType, AlphaOption::Premultiplied, GammaAndColorProfileOption::Applied);
    if (!decoder)
        return std::nullopt;
    decoder->setData(data, true);
    if (decoder->encodedDataStatus() == EncodedDataStatus::Error || !decoder->isSizeAvailable())
        return std::nullopt;
    FloatSize size = decoder->size();
    if (size.isEmpty())
        return std::nullopt;
    return ImageSize { .natural = size, .intrinsic = size, .ratio = size, .orientation = decoder->frameOrientationAtIndex(0) };
}

// The concrete size of an SVG image that nothing else sizes: CSS Images 3, "default sizing algorithm", with the default
// object size of 300 by 150. As WebKit's SVGImage::resolvedIntrinsicSize.
FloatSize naturalSVGSize(const SVGSVGElement& root)
{
    constexpr float defaultWidth = 300;
    constexpr float defaultHeight = 150;
    auto viewBox = root.viewBox();
    std::optional<float> ratio;
    if (!viewBox.isEmpty())
        ratio = viewBox.width() / viewBox.height();
    if (root.hasIntrinsicWidth() && root.hasIntrinsicHeight())
        return { root.intrinsicWidth(), root.intrinsicHeight() };
    if (root.hasIntrinsicWidth())
        return { root.intrinsicWidth(), ratio ? root.intrinsicWidth() / *ratio : defaultHeight };
    if (root.hasIntrinsicHeight())
        return { ratio ? root.intrinsicHeight() * *ratio : defaultWidth, root.intrinsicHeight() };
    if (!ratio)
        return { defaultWidth, defaultHeight };
    if (*ratio >= defaultWidth / defaultHeight)
        return { defaultWidth, defaultWidth / *ratio };
    return { defaultHeight * *ratio, defaultHeight };
}

std::optional<ImageSize> svgSize(FragmentedSharedBuffer& data)
{
    // A document of its own, with no window: it loads nothing and runs nothing.
    Ref settings = Settings::create();
    Ref document = XMLDocument::create(XMLDocument::HostConstruction { }, nullptr, settings.get(), aboutBlankURL());
    Ref decoder = TextResourceDecoder::create("image/svg+xml"_s);
    auto bytes = data.makeContiguous();
    document->setMarkupUnsafe(decoder->decodeAndFlush(bytes->span()), { });
    RefPtr root = dynamicDowncast<SVGSVGElement>(document->documentElement());
    if (!root || !document->wellFormed())
        return std::nullopt;
    auto intrinsic = FloatSize { root->intrinsicWidth(), root->intrinsicHeight() };
    auto ratio = root->viewBox().size();
    return ImageSize {
        .natural = naturalSVGSize(*root),
        .intrinsic = intrinsic,
        .ratio = ratio.isEmpty() ? intrinsic : ratio,
        .hasIntrinsicWidth = root->hasIntrinsicWidth(),
        .hasIntrinsicHeight = root->hasIntrinsicHeight(),
    };
}

// The image of one image resource: its size. Whatever would draw or animate it has nothing to do.
class SizedImage final : public CachedImageContent {
public:
    static Ref<SizedImage> create(ImageObserver& observer) { return adoptRef(*new SizedImage(observer)); }

    // Only a painter asks for the drawable image, and a window has none.
    Image& image() const final { RELEASE_ASSERT_NOT_REACHED(); }

    EncodedDataStatus setData(RefPtr<FragmentedSharedBuffer>&& data, bool allDataReceived) final
    {
        // The hook answers with the whole body, so a first, partial reading would only be done again.
        if (!allDataReceived)
            return EncodedDataStatus::Unknown;
        m_size = std::nullopt;
        if (data && !data->isEmpty())
            m_size = m_isSVG ? svgSize(*data) : bitmapSize(*data, m_mimeType);
        return m_size ? EncodedDataStatus::Complete : EncodedDataStatus::Error;
    }
    bool tryReplaceData(Ref<FragmentedSharedBuffer>&&) final { return true; }
    void clearImageObserver() final { }

    bool isNull() const final { return !m_size; }
    // An SVG image too is only a size here; the cache of drawn sizes that CachedImage keeps for one is not needed.
    bool isBitmapImage() const final { return true; }
    bool isSVGImage() const final { return false; }
    bool drawsSVGImage() const final { return false; }
    bool isAnimated() const final { return false; }
    bool currentFrameIsComplete() const final { return !!m_size; }

    bool usesContainerSize() const final { return false; }
    void setContainerSize(const FloatSize&) final { }
    bool hasNaturalAspectRatio() const final { return m_size && !m_size->ratio.isEmpty(); }
    bool hasIntrinsicWidth() const final { return m_size && m_size->hasIntrinsicWidth; }
    bool isDimensionless() const final { return m_size && !m_size->hasIntrinsicWidth && !m_size->hasIntrinsicHeight && m_size->ratio.isEmpty(); }
    bool hasRelativeWidth() const final { return false; }
    bool hasRelativeHeight() const final { return false; }
    FloatSize size(ImageOrientation orientation) const final
    {
        return m_size ? turned(m_size->natural, orientation) : FloatSize { };
    }
    void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio) final
    {
        if (!m_size)
            return;
        auto intrinsic = turned(m_size->intrinsic, ImageOrientation::Orientation::FromImage);
        intrinsicWidth = intrinsic.width();
        intrinsicHeight = intrinsic.height();
        intrinsicRatio = turned(m_size->ratio, ImageOrientation::Orientation::FromImage);
    }
    bool hasHDRContent() const final { return false; }
    URL sourceURL() const final { return m_url; }
    bool renderingTaintsOrigin() const final { return false; }
    std::optional<bool> allowsAnimation() const final { return std::nullopt; }
    void setAllowsAnimation(std::optional<bool>) final { }
    SVGDocument* svgDocument() const final { return nullptr; }
    void subresourcesAreFinished(Document*, CompletionHandler<void()>&& completion) final { completion(); }

    void startAnimationAsynchronously() final { }
    void scheduleStartAnimation() final { }
    void stopAnimation() final { }
    void resumeAnimation() final { }
    void resetAnimation() final { }
    void stopDecodingWorkQueue() final { }
    void destroyDecodedData(bool) final { }
    bool holdsOnlyReferenceToImage() const final { return true; }

private:
    explicit SizedImage(ImageObserver& observer)
        : m_url(observer.sourceUrl())
        , m_mimeType(observer.mimeType())
        , m_isSVG(equalLettersIgnoringASCIICase(m_mimeType, "image/svg+xml"_s))
    {
    }

    // A photograph taken on its side says so (EXIF), and is shown upright unless image-orientation says none.
    FloatSize turned(FloatSize size, ImageOrientation orientation) const
    {
        auto used = orientation == ImageOrientation::Orientation::FromImage ? m_size->orientation : orientation;
        return used.usesWidthAsHeight() ? size.transposedSize() : size;
    }

    const URL m_url;
    const String m_mimeType;
    const bool m_isSVG;
    std::optional<ImageSize> m_size;
};

class SizedImages final : public CachedImageContentProvider {
public:
    RefPtr<CachedImageContent> createContent(ImageObserver& observer) final { return SizedImage::create(observer); }
    Image& nullImage() final { RELEASE_ASSERT_NOT_REACHED(); }
    std::pair<Image*, float> brokenImage(float) final { return { nullptr, 1 }; }
    // The size of WebKit's icon for an image that did not load (missingImage.png), at any resolution: layout leaves room for it.
    FloatSize brokenImageSize(float) final { return { 16, 16 }; }
    bool systemAllowsAnimationControls() const final { return false; }
};

} // namespace

void margen::installImageSizes()
{
    // A program that links the image layer of a painter has drawable images, which know their size.
    static NeverDestroyed<SizedImages> images;
    if (!CachedImageContentProvider::installed())
        CachedImageContentProvider::install(&images.get());
}
