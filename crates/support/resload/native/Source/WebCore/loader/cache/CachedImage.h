/*
    Copyright (C) 1998 Lars Knoll (knoll@mpi-hd.mpg.de)
    Copyright (C) 2001 Dirk Mueller <mueller@kde.org>
    Copyright (C) 2006 Samuel Weinig (sam.weinig@gmail.com)
    Copyright (C) 2004-2025 Apple Inc. All rights reserved.

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Library General Public
    License as published by the Free Software Foundation; either
    version 2 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Library General Public License for more details.

    You should have received a copy of the GNU Library General Public License
    along with this library; see the file COPYING.LIB.  If not, write to
    the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
    Boston, MA 02110-1301, USA.
*/

#pragma once

#include <WebCore/CachedImageContent.h>
#include <WebCore/CachedResource.h>
#include <WebCore/ImageObserver.h>
#include <WebCore/ImageOrientation.h>
#include <WebCore/ImageSizeType.h>
#include <WebCore/IntRect.h>
#include <WebCore/LayoutSize.h>
#include <WebCore/ResourceLoadDriver.h>
#include <WebCore/SVGImageCacheHandle.h>
#include <wtf/HashMap.h>
#include <wtf/HashSet.h>

namespace WebCore {

class SVGImageCache;

class CachedImageClient;
class CachedResourceLoader;
class Document;
class WeakPtrImplWithEventTargetData;
class FloatSize;
class Image;
class MemoryCache;
class RenderObject;

// A loaded image resource: its encoded bytes, the state of their load and the clients that wait for them. The drawable
// image the bytes become (its CachedImageContent) comes from the image layer's CachedImageContentProvider; without one
// installed the resource loads and keeps its bytes but never has an image (see CachedImageContent.h).
class CachedImage final : public CachedResource {
    friend class MemoryCache;

public:
    CachedImage(CachedResourceRequest&&, PAL::SessionID, const CookieRequestHeaderProvider*);
    // A loaded resource with no request that holds content the program already has (WebKit's manually cached images).
    CachedImage(RefPtr<CachedImageContent>&&, PAL::SessionID, const CookieRequestHeaderProvider*);
    virtual ~CachedImage();

    // The image to draw: the broken-image icon after an error, the image the bytes became, or the provider's null image
    // while there is none yet. Null when no CachedImageContentProvider is installed: then there is nothing to draw.
    WEBCORE_EXPORT Image* image() const;
    // As image(), but an SVG image laid out for this renderer's container size gives that container's image.
    WEBCORE_EXPORT Image* imageForRenderer(const RenderObject*);
    bool hasImage() const { return m_content.get(); }

    // The broken-image icon at the resolution closest to deviceScaleFactor, and that resolution. Null when no
    // CachedImageContentProvider is installed.
    std::pair<Image*, float> brokenImage(float deviceScaleFactor) const;
    // The size of that icon in CSS pixels. Empty when no CachedImageContentProvider is installed.
    FloatSize brokenImageSize(float deviceScaleFactor) const;
    bool NODELETE willPaintBrokenImage() const;

    // What a renderer contributes to the size of its image: the orientation its style asks for, which bitmap images
    // follow (RenderElement::imageOrientation()), and its client (RenderObject::cachedImageClient()), whose container
    // size an SVG image was laid out at (setContainerContextForClient). The defaults are what an element without a
    // renderer gets: the orientation the image data gives, and no container.
    struct RendererInputs {
        ImageOrientation orientation { ImageOrientation::Orientation::FromImage };
        const CachedImageClient* client { nullptr };
    };

    bool canRender(const RendererInputs& renderer, float multiplier) { return !errorOccurred() && !imageSize(renderer, multiplier).isEmpty(); }

    void setAllowsOrientationOverride(bool b) { m_allowsOrientationOverride = b; }
    bool allowsOrientationOverride() const { return m_allowsOrientationOverride; }

    void setContainerContextForClient(const CachedImageClient&, const LayoutSize&, float, const URL&);
    bool usesImageContainerSize() const { return m_content && m_content->usesContainerSize(); }
    bool imageHasNaturalAspectRatio() const { return m_content && m_content->hasNaturalAspectRatio(); }
    bool imageHasRelativeWidth() const { return m_content && m_content->hasRelativeWidth(); }
    bool imageHasRelativeHeight() const { return m_content && m_content->hasRelativeHeight(); }

    // What the DOM asks about the image it would draw (image()), answered without the drawing code: by the content while
    // image() is the content's image, otherwise as for the broken-image icon or the null image, plain bitmaps that taint
    // nothing, have no source URL, no SVG document, no animation override and no subresources left to load.
    bool imageRenderingTaintsOrigin() const;
    URL imageSourceURL() const;
    std::optional<bool> imageAllowsAnimation() const;
    void setImageAllowsAnimation(std::optional<bool>);
    SVGDocument* imageSVGDocument() const;
    // What a renderer asks about that image. The broken-image icon and the null image are plain bitmaps: they have no
    // animation and no SVG intrinsic size, and only the icon has a complete frame.
    bool imageIsBitmap() const;
    bool imageIsSVG() const;
    bool imageIsAnimated() const;
    bool imageIsDimensionless() const;
    bool imageHasIntrinsicWidth() const;
    bool imageCurrentFrameIsComplete() const;
    void scheduleStartImageAnimation();
    void stopImageAnimation();
    void resumeImageAnimation();
    void resetImageAnimation();
    void imageSubresourcesAreFinished(Document*, CompletionHandler<void()>&&);

    void updateBuffer(const FragmentedSharedBuffer&) override;
    void finishLoading(const FragmentedSharedBuffer*, const NetworkLoadMetrics&) override;

    using SizeType = ImageSizeType;
    static constexpr SizeType UsedSize = ImageSizeType::UsedSize;
    static constexpr SizeType IntrinsicSize = ImageSizeType::IntrinsicSize;
    // The size of the image as a renderer with these inputs lays it out (UsedSize) or as the image data gives it
    // (IntrinsicSize). Empty while the image has no content.
    WEBCORE_EXPORT FloatSize imageSize(const RendererInputs&) const;
    // This method takes a zoom multiplier that can be used to increase the natural size of the image by the zoom.
    // A non-empty side does not shrink below one pixel when zoomed.
    LayoutSize imageSize(const RendererInputs&, float multiplier, SizeType = UsedSize, float density = 1.0f) const;
    LayoutSize unclampedImageSize(const RendererInputs&, float multiplier, SizeType = UsedSize, float density = 1.0f) const;
    void computeIntrinsicDimensions(float& intrinsicWidth, float& intrinsicHeight, FloatSize& intrinsicRatio);

    bool hasHDRContent() const;

    bool isManuallyCached() const { return m_isManuallyCached; }
    RevalidationDecision makeRevalidationDecision(CachePolicy) const override;
    void load(ResourceLoadDriver&) override;

    bool NODELETE isOriginClean(RequestOrigin*);

    bool NODELETE isClientWaitingForAsyncDecoding(const CachedImageClient&) const;
    void addClientWaitingForAsyncDecoding(CachedImageClient&);
    void removeAllClientsWaitingForAsyncDecoding();

    bool hasRendererClients() const;

    void setForceUpdateImageDataEnabledForTesting(bool enabled) { m_forceUpdateImageDataEnabledForTesting =  enabled; }

    bool stillNeedsLoad() const override { return !errorOccurred() && status() == Unknown && !isLoading(); }
    bool canSkipRevalidation(const ResourceLoadDriver&, const CachedResourceRequest&) const;

    bool isVisibleInViewport(const Document&) const;
    bool allowsAnimation(const Image&) const;

private:
    FloatSize internalImageSize(const RendererInputs&, float multiplier, SizeType, float density) const;

    void clear();
    // Whether the image is this resource's content (the observer callbacks name the image they are about).
    bool isImage(const Image& image) const { return m_content && &image == &m_content->image(); }
    // The content whose image image() gives: null after an error that shows the broken-image icon, and while there is none.
    CachedImageContent* drawnContent() const { return errorOccurred() && m_shouldPaintBrokenImage ? nullptr : m_content.get(); }

    void setBodyDataFrom(const CachedResource&) final;

    void createImage();
    void clearImage();
    // If not null, changeRect is the changed part of the image.
    void notifyObservers(const IntRect* changeRect = nullptr);
    void checkShouldPaintBrokenImage();

    void switchClientsToRevalidatedResource() final;
    bool mayTryReplaceEncodedData() const final { return true; }

    void didAddClient(CachedResourceClient&) final;
    void didRemoveClient(CachedResourceClient&) final;

    void allClientsRemoved() override;
    void destroyDecodedData() override;
    void destroyDecodedDataForMemoryPressure() final { if (RefPtr content = m_content) content->destroyDecodedData(); }

    bool shouldDeferUpdateImageData() const;
    RefPtr<SharedBuffer> convertedDataIfNeeded(const FragmentedSharedBuffer* data) const;
    void didUpdateImageData();
    EncodedDataStatus updateImageData(bool allDataReceived);
    void updateData(const SharedBuffer&) override;
    void error(CachedResource::Status) override;
    void responseReceived(ResourceResponse&&) override;

    // For compatibility, images keep loading even if there are HTTP errors.
    bool shouldIgnoreHTTPStatusCodeErrors() const override { return true; }

    class CachedImageObserver final : public ImageObserver {
    public:
        static Ref<CachedImageObserver> create(CachedImage& image) { return adoptRef(*new CachedImageObserver(image)); }
        WeakHashSet<CachedImage>& cachedImages() LIFETIME_BOUND { return m_cachedImages; }
        const WeakHashSet<CachedImage>& cachedImages() const LIFETIME_BOUND { return m_cachedImages; }

    private:
        explicit CachedImageObserver(CachedImage&);

        // ImageObserver API
        URL sourceUrl() const override { return !m_cachedImages.isEmptyIgnoringNullReferences() ? (*m_cachedImages.begin()).url() : URL(); }
        String mimeType() const override { return !m_cachedImages.isEmptyIgnoringNullReferences() ? (*m_cachedImages.begin()).mimeType() : emptyString(); }
        unsigned numberOfClients() const override { return !m_cachedImages.isEmptyIgnoringNullReferences() ? (*m_cachedImages.begin()).numberOfClients() : 0; }
        long long expectedContentLength() const override { return !m_cachedImages.isEmptyIgnoringNullReferences() ? (*m_cachedImages.begin()).expectedContentLength() : 0; }

        void encodedDataStatusChanged(const Image&, EncodedDataStatus) final;
        void decodedSizeChanged(const Image&, long long delta) final;
        void didDraw(const Image&) final;

        bool canDestroyDecodedData(const Image&) const final;
        void imageFrameAvailable(const Image&, ImageAnimatingState, const IntRect* changeRect = nullptr, DecodingStatus = DecodingStatus::Invalid) final;
        void changedInRect(const Image&, const IntRect*) final;
        void imageContentChanged(const Image&) final;
        void scheduleRenderingUpdate(const Image&) final;

        bool allowsAnimation(const Image&) const final;
        const Settings* settings() final
        {
            if (m_cachedImages.isEmptyIgnoringNullReferences())
                return nullptr;
            auto& settings = (*m_cachedImages.begin()).m_settings;
            return settings ? &settings->settings() : nullptr;
        }
        bool useSystemDarkAppearance() const final { return !m_cachedImages.isEmptyIgnoringNullReferences() && m_cachedImages.begin()->useSystemDarkAppearance(); }

        WeakHashSet<CachedImage> m_cachedImages;
    };

    void encodedDataStatusChanged(const Image&, EncodedDataStatus);
    void decodedSizeChanged(const Image&, long long delta);
    void didDraw(const Image&);
    bool canDestroyDecodedData(const Image&) const;
    void imageFrameAvailable(const Image&, ImageAnimatingState, const IntRect* changeRect = nullptr, DecodingStatus = DecodingStatus::Invalid);
    void changedInRect(const Image&, const IntRect*);
    void imageContentChanged(const Image&);
    void scheduleRenderingUpdate(const Image&);
    bool useSystemDarkAppearance() const;

    void updateBufferInternal(const FragmentedSharedBuffer&);

    void didReplaceSharedBufferContents() override;

    struct ContainerContext {
        LayoutSize containerSize;
        float containerZoom;
        URL imageURL;
    };

    using ContainerContextRequests = HashMap<SingleThreadWeakRef<const CachedImageClient>, ContainerContext>;
    ContainerContextRequests m_pendingContainerContextRequests;

    SingleThreadWeakHashSet<CachedImageClient> m_clientsWaitingForAsyncDecoding;

    RefPtr<CachedImageObserver> m_imageObserver;
    // The image the bytes became; null until the provider creates it, and always without a provider.
    RefPtr<CachedImageContent> m_content;
    std::unique_ptr<SVGImageCacheHandle> m_svgImageCache;

    MonotonicTime m_lastUpdateImageDataTime;

    RefPtr<ResourceLoadScope> m_skippingRevalidationScope;
    RefPtr<const ResourceSettingsHandle> m_settings;

    static constexpr unsigned maxUpdateImageDataCount = 4;
    unsigned m_updateImageDataCount : 3;
    bool m_isManuallyCached : 1;
    bool m_shouldPaintBrokenImage : 1;
    bool m_forceUpdateImageDataEnabledForTesting : 1;
    bool m_allowsOrientationOverride : 1;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_CACHED_RESOURCE(CachedImage, CachedResource::Type::ImageResource)
