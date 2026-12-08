/*
 * Copyright (C) 2006-2025 Apple Inc. All rights reserved.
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
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. 
 */

#include "config.h"
#include "ImageDocument.h"

#include "CachedImage.h"
#include "ContainerNodeInlines.h"
#include "DocumentLayoutQueries.h"
#include "DocumentUIClient.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "EventListener.h"
#include "EventNames.h"
#include "HTMLBodyElement.h"
#include "HTMLHeadElement.h"
#include "HTMLHtmlElement.h"
#include "HTMLImageElement.h"
#include "HTMLNames.h"
#include "LayoutSize.h"
#include "LocalizedStrings.h"
#include "MIMETypeRegistry.h"
#include "MouseEvent.h"
#include "RawDataDocumentParser.h"
#include "ResourceResponse.h"
#include "Settings.h"
#include "StyleEnvironment.h"
#include <pal/text/TextEncoding.h>
#include <wtf/MathExtras.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(ImageDocument);

using namespace HTMLNames;

#if !PLATFORM(IOS_FAMILY)
class ImageEventListener final : public EventListener {
public:
    static Ref<ImageEventListener> create(ImageDocument& document) { return adoptRef(*new ImageEventListener(document)); }

private:
    explicit ImageEventListener(ImageDocument& document)
        : EventListener(ImageEventListenerType)
        , m_document(document)
    {
    }

    bool operator==(const EventListener&) const override;
    void handleEvent(ScriptExecutionContext&, Event&) override;

    WeakPtr<ImageDocument, WeakPtrImplWithEventTargetData> m_document;
};
#endif

class ImageDocumentParser final : public RawDataDocumentParser {
public:
    static Ref<ImageDocumentParser> create(ImageDocument& document)
    {
        return adoptRef(*new ImageDocumentParser(document));
    }

private:
    explicit ImageDocumentParser(ImageDocument& document)
        : RawDataDocumentParser(document)
    {
    }

    ImageDocument& document() const;

    void appendBytes(DocumentWriter&, std::span<const uint8_t>) override;
    void finish() override;
};

class ImageDocumentElement final : public HTMLImageElement {
    WTF_MAKE_TZONE_ALLOCATED(ImageDocumentElement);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(ImageDocumentElement);
public:
    static Ref<ImageDocumentElement> create(ImageDocument&);

private:
    explicit ImageDocumentElement(ImageDocument& document)
        : HTMLImageElement(imgTag, document)
        , m_imageDocument(document)
    {
    }

    virtual ~ImageDocumentElement();
    void didMoveToNewDocument(Document& oldDocument, Document& newDocument) override;

    WeakPtr<ImageDocument, WeakPtrImplWithEventTargetData> m_imageDocument;
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(ImageDocumentElement);

inline Ref<ImageDocumentElement> ImageDocumentElement::create(ImageDocument& document)
{
    Ref image = adoptRef(*new ImageDocumentElement(document));
    image->suspendIfNeeded();
    return image;
}

// --------

HTMLImageElement* ImageDocument::imageElement() const
{
    return m_imageElement.get();
}

LayoutSize ImageDocument::imageSize()
{
    RefPtr imageElement = m_imageElement;
    ASSERT(imageElement);
    updateStyleIfNeeded();
    RefPtr cachedImage = imageElement->cachedImage();
    if (!cachedImage)
        return { };
    return DOMLayerRegistry::render().layoutQueries(*this).imageSizeForElement(*imageElement, *cachedImage, boundHost() ? boundHost()->styleEnvironment().pageZoomFactor() : 1);
}

void ImageDocument::updateDuringParsing()
{
    if (!settings().areImagesEnabled())
        return;

    if (!m_imageElement)
        createDocumentStructure();

    if (!boundHost())
        return;

    if (RefPtr buffer = protect(boundHost())->mainResourceData(*this)) {
        if (RefPtr cachedImage = m_imageElement->cachedImage())
            cachedImage->updateBuffer(*buffer);
    }

    imageUpdated();
}

void ImageDocument::finishedParsing()
{
    if (parser()->isStopped()) {
        HTMLDocument::finishedParsing();
        return;
    }

    if (RefPtr imageElement = m_imageElement; imageElement && imageElement->cachedImage()) {
        RefPtr cachedImage = *imageElement->cachedImage();
        Ref host = *boundHost();
        RefPtr data = host->mainResourceData(*this);

        // If this is a multipart image, make a copy of the current part, since the resource data
        // will be overwritten by the next part.
        if (data && host->isLoadingMultipartContent(*this))
            data = data->copy();

        cachedImage->finishLoading(data.get(), { });
        cachedImage->finish();

        // Report the natural image size in the page title, regardless of zoom level.
        // At a zoom level of 1 the image is guaranteed to have an integer size.
        updateStyleIfNeeded();
        IntSize size = flooredIntSize(DOMLayerRegistry::render().layoutQueries(*this).imageSizeForElement(*imageElement, *cachedImage, 1));
        if (size.width()) {
            // Compute the title. We use the decoded filename of the resource, falling
            // back on the hostname if there is no path.
            String name = PAL::decodeURLEscapeSequences(url().lastPathComponent());
            if (name.isEmpty())
                name = url().host().toString();
            setTitle(imageTitle(name, size));
        }

        imageUpdated();
    }

    HTMLDocument::finishedParsing();
}

inline ImageDocument& NODELETE ImageDocumentParser::document() const
{
    // Only used during parsing, so document is guaranteed to be non-null.
    ASSERT(RawDataDocumentParser::document());
    return downcast<ImageDocument>(*RawDataDocumentParser::document());
}

void ImageDocumentParser::appendBytes(DocumentWriter&, std::span<const uint8_t>)
{
    protect(document())->updateDuringParsing();
}

void ImageDocumentParser::finish()
{
    protect(document())->finishedParsing();
}

ImageDocument::ImageDocument(DocumentHost& host, const Settings& settings, const URL& url)
    : HTMLDocument(HostConstruction { }, &host, settings, url, { }, { DocumentClass::Image })
    , m_imageElement(nullptr)
    , m_imageSizeIsKnown(false)
#if !PLATFORM(IOS_FAMILY)
    , m_didShrinkImage(false)
#endif
    , m_shouldShrinkImage(settings.shrinksStandaloneImagesToFit() && host.isMainFrame())
{
    setCompatibilityMode(DocumentCompatibilityMode::NoQuirksMode);
    lockCompatibilityMode();
}
    
Ref<DocumentParser> ImageDocument::createParser()
{
    return ImageDocumentParser::create(*this);
}

void ImageDocument::createDocumentStructure()
{
    Ref rootElement = HTMLHtmlElement::create(*this);
    appendChild(rootElement);
    rootElement->setInlineStyleProperty(CSSPropertyHeight, 100, CSSUnitType::CSS_PERCENTAGE);

    // We need a <head> so that the call to setTitle() later on actually has an <head> to append to <title> to.
    Ref head = HTMLHeadElement::create(*this);
    rootElement->appendChild(head);

    RefPtr documentHost = boundHost();
    Ref body = HTMLBodyElement::create(*this);
    body->setAttribute(styleAttr, "margin: 0px; height: 100%"_s);
    if (auto* response = documentHost ? documentHost->currentDocumentResponse(*this) : nullptr; response && MIMETypeRegistry::isPDFMIMEType(response->mimeType()))
        body->setInlineStyleProperty(CSSPropertyBackgroundColor, "white"_s);
    rootElement->appendChild(body);
    
    Ref imageElement = ImageDocumentElement::create(*this);
    if (m_shouldShrinkImage)
        imageElement->setAttribute(styleAttr, "-webkit-user-select:none; display:block; margin:auto; padding:env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left);"_s);
    else
        imageElement->setAttribute(styleAttr, "-webkit-user-select:none; display:block; padding:env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left);"_s);
    imageElement->setLoadManually(true);
    imageElement->setAttributeWithoutSynchronization(srcAttr, AtomString { url().string() });
    if (RefPtr cachedImage = imageElement->cachedImage(); documentHost && cachedImage) {
        if (auto* response = documentHost->currentDocumentResponse(*this))
            cachedImage->setResponse(ResourceResponse { *response });
    }
    body->appendChild(imageElement);
    imageElement->setLoadManually(false);
    
    if (m_shouldShrinkImage) {
#if PLATFORM(IOS_FAMILY)
        // Set the viewport to be in device pixels (rather than the default of 980).
        processViewport("width=device-width,viewport-fit=cover"_s, ViewportArguments::Type::ImageDocument);
#else
        Ref listener = ImageEventListener::create(*this);
        imageElement->addEventListener(eventNames().clickEvent, WTF::move(listener));
#endif
    }

    m_imageElement = imageElement.get();
}

void ImageDocument::imageUpdated()
{
    ASSERT(m_imageElement);

    if (m_imageSizeIsKnown)
        return;

    LayoutSize imageSize = this->imageSize();
    if (imageSize.isEmpty())
        return;

    m_imageSizeIsKnown = true;

    if (m_shouldShrinkImage) {
#if PLATFORM(IOS_FAMILY)
        FloatSize screenSize = pageHost()->styleEnvironment().screenSize();
        if (imageSize.width() > screenSize.width())
            processViewport(makeString("width="_s, imageSize.width().toInt(), ",viewport-fit=cover"_s), ViewportArguments::Type::ImageDocument);

        if (pageHost())
            pageHost()->uiClient().imageOrMediaDocumentSizeChanged(IntSize(imageSize.width(), imageSize.height()));
#else
        // Call didChangeViewSize for its side effect of sizing the image.
        didChangeViewSize();
#endif
    }
}

#if !PLATFORM(IOS_FAMILY)
float ImageDocument::scale()
{
    if (!m_imageElement)
        return 1;

    if (!frameView())
        return 1;

    LayoutSize imageSize = this->imageSize();

    auto viewportSize = DOMLayerRegistry::render().layoutQueries(*this).visibleViewSize(*this);
    if (!viewportSize)
        return 1;
    float widthScale = viewportSize->width() / imageSize.width().toFloat();
    float heightScale = viewportSize->height() / imageSize.height().toFloat();

    return std::min(widthScale, heightScale);
}

void ImageDocument::resizeImageToFit()
{
    RefPtr imageElement = m_imageElement;
    if (!imageElement)
        return;

    LayoutSize imageSize = this->imageSize();

    float scale = this->scale();
    imageElement->setIntegralAttribute(widthAttr, imageSize.width() * scale);
    imageElement->setIntegralAttribute(heightAttr, imageSize.height() * scale);

    imageElement->setInlineStyleProperty(CSSPropertyCursor, CSSValueZoomIn);
}

void ImageDocument::restoreImageSize()
{
    if (!m_imageSizeIsKnown)
        return;

    RefPtr imageElement = m_imageElement;
    if (!imageElement)
        return;

    LayoutSize imageSize = this->imageSize();
    imageElement->setUnsignedIntegralAttribute(widthAttr, imageSize.width().toUnsigned());
    imageElement->setUnsignedIntegralAttribute(heightAttr, imageSize.height().toUnsigned());

    if (imageFitsInWindow())
        imageElement->removeInlineStyleProperty(CSSPropertyCursor);
    else
        imageElement->setInlineStyleProperty(CSSPropertyCursor, CSSValueZoomOut);

    m_didShrinkImage = false;
}

bool ImageDocument::imageFitsInWindow()
{
    if (!m_imageElement)
        return true;

    if (!frameView())
        return true;

    LayoutSize imageSize = this->imageSize();
    auto viewportSize = DOMLayerRegistry::render().layoutQueries(*this).visibleViewSize(*this);
    if (!viewportSize)
        return true;
    return imageSize.width() <= viewportSize->width() && imageSize.height() <= viewportSize->height();
}

void ImageDocument::didChangeViewSize()
{
    if (!m_imageSizeIsKnown)
        return;

    RefPtr imageElement = m_imageElement;
    if (!imageElement)
        return;

    bool fitsInWindow = imageFitsInWindow();

    // If the image has been explicitly zoomed in, restore the cursor if the image fits
    // and set it to a zoom out cursor if the image doesn't fit
    if (!m_shouldShrinkImage) {
        if (fitsInWindow)
            imageElement->removeInlineStyleProperty(CSSPropertyCursor);
        else
            imageElement->setInlineStyleProperty(CSSPropertyCursor, CSSValueZoomOut);
        return;
    }

    if (m_didShrinkImage) {
        // If the window has been resized so that the image fits, restore the image size,
        // otherwise update the restored image size.
        if (fitsInWindow)
            restoreImageSize();
        else
            resizeImageToFit();
    } else {
        // If the image isn't resized but needs to be, then resize it.
        if (!fitsInWindow) {
            resizeImageToFit();
            m_didShrinkImage = true;
        }
    }
}

void ImageDocument::imageClicked(int x, int y)
{
    if (!m_imageSizeIsKnown || imageFitsInWindow())
        return;

    m_shouldShrinkImage = !m_shouldShrinkImage;

    if (m_shouldShrinkImage) {
        // Call didChangeViewSize for its side effect of sizing the image.
        didChangeViewSize();
    } else {
        restoreImageSize();

        updateLayout();

        if (!frameView())
            return;

        float scale = this->scale();

        auto viewportSize = DOMLayerRegistry::render().layoutQueries(*this).visibleViewSize(*this);
        if (!viewportSize)
            return;
        int scrollX = truncateFloatToInt32(x / scale - viewportSize->width() / 2.0f);
        int scrollY = truncateFloatToInt32(y / scale - viewportSize->height() / 2.0f);

        DOMLayerRegistry::render().layoutQueries(*this).setViewScrollPosition(*this, IntPoint(scrollX, scrollY));
    }
}

void ImageEventListener::handleEvent(ScriptExecutionContext&, Event& event)
{
    RefPtr document = m_document;
    if (auto* mouseEvent = dynamicDowncast<MouseEvent>(event); mouseEvent && isAnyClick(event) && document)
        document->imageClicked(mouseEvent->offsetX(), mouseEvent->offsetY());
}

bool ImageEventListener::operator==(const EventListener& other) const
{
    // All ImageEventListener objects compare as equal; OK since there is only one per document.
    return other.type() == ImageEventListenerType;
}
#endif

// --------

ImageDocumentElement::~ImageDocumentElement()
{
    if (RefPtr imageDocument = m_imageDocument)
        imageDocument->disconnectImageElement();
}

void ImageDocumentElement::didMoveToNewDocument(Document& oldDocument, Document& newDocument)
{
    if (RefPtr imageDocument = std::exchange(m_imageDocument, nullptr))
        imageDocument->disconnectImageElement();
    HTMLImageElement::didMoveToNewDocument(oldDocument, newDocument);
}

}
