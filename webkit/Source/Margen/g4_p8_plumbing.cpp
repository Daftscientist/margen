// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "margen/margen.h"
#include "CachedImage.h"
#include "CachedImageClient.h"
#include "CachedResourceSlot.h"
#include "CSSImageValue.h"
#include "CSSValue.h"
#include "CSSSerializationContext.h"
#include "Document.h"
#include "ContainerNodeInlines.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include <WebCore/G4StyleImageClient.h>
#include "Gradient.h"
#include "GradientImage.h"
#include "HTMLNames.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "NullGraphicsContext.h"
#include "Page.h"
#include "RenderElement.h"
#include "StyleCachedImage.h"
#include "StyleColorImage.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleCrossfadeImage.h"
#include "StyleFilterImage.h"
#include "StyleGradientImage.h"
#include "StyleImageCreation.h"
#include "StyleImageRenderer.h"
#include "StyleInvalidImage.h"
#include "StylePendingResources.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#define CHECK(value) do { if (!(value)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #value); std::exit(1); } } while (false)
using namespace WebCore;

static Color distinctiveColor(unsigned char r, unsigned char g, unsigned char b)
{
    return Color { SRGBA<uint8_t> { r, g, b, 255 } };
}

class CountingClient final : public Style::StyleImageClient {
public:
    class Listener final : public CachedImageClient, public RefCounted<Listener> {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Listener);
    public:
        static Ref<Listener> create(CountingClient& owner) { return adoptRef(*new Listener(owner)); }
        void ref() const final { RefCounted::ref(); }
        void deref() const final { RefCounted::deref(); }
        void imageChanged(CachedImage* image, const IntRect* rect) final { m_owner.observedResource = image; m_owner.imageChanged(image, rect); }
    private:
        explicit Listener(CountingClient& owner) : m_owner(owner) { }
        CountingClient& m_owner;
    };
    CountingClient() : m_listener(Listener::create(*this)) { }
    Style::StyleImageClientIdentifier identifier() const final { return m_identifier; }
    CachedImageClient& resourceClient() const final { return m_listener; }
    void imageChanged(Style::StyleWrappedImagePtr image, const IntRect* rect) final
    {
        ++notifications;
        lastImage = image;
        lastRect = rect ? std::optional<IntRect>(*rect) : std::nullopt;
    }
    unsigned notifications { 0 };
    const void* lastImage { nullptr };
    CachedImage* observedResource { nullptr };
    std::optional<IntRect> lastRect;
private:
    Style::StyleImageClientIdentifier m_identifier { Style::StyleImageClientIdentifier::generate() };
    Ref<Listener> m_listener;
};

// No Document, renderer or graphics context is constructed by this check.
static void checkDescriptorsAndLifetime()
{
    auto computed = Style::ComputedStyle::create();
    Ref<Style::Image> image = Style::ColorImage::create(Style::Color { distinctiveColor(17, 83, 149) });
    Ref<Style::Image> same = Style::ColorImage::create(Style::Color { distinctiveColor(17, 83, 149) });
    CHECK(image.get() == same.get());
    CHECK(!image->isPending());
    CHECK(!image->attachment());
    CHECK(image->imageHasRelativeWidth());
    CHECK(!image->imageHasNaturalDimensions());
    CHECK(image->computedStyleValue(computed)->cssText(CSS::SerializationContext { }) == same->computedStyleValue(computed)->cssText(CSS::SerializationContext { }));
    {
        auto imageStyle = Style::ComputedStyle::create();
        imageStyle.setBackgroundLayers(Style::BackgroundLayers { Style::BackgroundLayer { RefPtr<Style::Image> { image.ptr() } } });
        auto clone = Style::ComputedStyle::clone(imageStyle);
        CHECK(clone.backgroundLayers().computedFirst().image().tryStyleImage().get() == image.ptr());
        CHECK(!image->attachment());
    }
    Ref clientOwner = adoptRef(*new CountingClient);
    auto& client = clientOwner.get();
    Ref otherOwner = adoptRef(*new CountingClient);
    auto& other = otherOwner.get();
    CHECK(client.identifier() != other.identifier());
    auto count = image->refCount();
    image->addClient(client);
    image->addClient(client);
    CHECK(image->refCount() == count + 1);
    CHECK(image->hasClient(client));
    image->removeClient(client);
    CHECK(image->hasClient(client));
    CHECK(image->refCount() == count + 1);
    image->removeClient(client);
    CHECK(!image->hasClient(client));
    CHECK(image->refCount() == count);
    unsigned destroyed = 0;
    struct Attachment final : Style::StyleImageAttachment {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Attachment);
    public:
        explicit Attachment(unsigned& count) : count(count) { }
        ~Attachment() final { ++count; }
        unsigned& count;
    };
    image->setAttachment(makeUnique<Attachment>(destroyed));
    CHECK(!destroyed);
    image = Style::InvalidImage::create();
    CHECK(destroyed == 1);
    std::puts("P8 descriptors: equality/serialization/metadata/drop, counted neutral lifetime, virtual attachment destruction OK");
}

static Document& documentForURL(const char* url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            result = frame->document();
    });
    CHECK(result);
    return *result;
}

static RenderElement& rendererFor(Document& document, const char* id)
{
    auto element = document.getElementById(AtomString(WTF::String::fromUTF8(id)));
    CHECK(element && element->renderer());
    return *element->renderer();
}

static Ref<Style::Image> background(RenderElement& renderer)
{
    RefPtr image = renderer.style().backgroundLayers().computedFirst().image().tryStyleImage();
    CHECK(image);
    return image.releaseNonNull();
}

static void checkFactsAndRealization(Document& document)
{
    auto& renderer = rendererFor(document, "gradient");
    auto descriptor = background(renderer);
    CHECK(descriptor->isGradientImage());
    auto inputs = StyleCompose::StyleImageRenderer::inputsForRenderer(&renderer);
    CHECK(inputs.style == &renderer.style());
    CHECK(inputs.firstLineStyle == &renderer.firstLineStyle());
    // Realization facts never create the renderer's image client: its identifier is asked for separately, on demand.
    CHECK(!inputs.client);
    CHECK(StyleCompose::StyleImageRenderer::clientIdentifierForRenderer(renderer) == renderer.styleImageClient().identifier());
    CHECK(inputs.currentColor == distinctiveColor(17, 83, 149));
    CHECK(inputs.scaleFactor == 2);
    CHECK(inputs.firstLineStyle->color() == distinctiveColor(191, 37, 61));
    auto detached = StyleCompose::StyleImageRenderer::inputsForRenderer(nullptr);
    CHECK(!detached.style && !detached.firstLineStyle);
    CHECK(detached.scaleFactor == 1);
    auto realize = StyleCompose::StyleImageRenderer(descriptor);
    auto normal = realize.image(&renderer, { 41, 23 }, NullGraphicsContext(), false);
    auto first = realize.image(&renderer, { 41, 23 }, NullGraphicsContext(), true);
    CHECK(normal && first);
    auto* normalGradient = dynamicDowncast<GradientImage>(*normal);
    auto* firstGradient = dynamicDowncast<GradientImage>(*first);
    CHECK(normalGradient && firstGradient);
    CHECK(normalGradient->gradient().stops().stops().first().color == distinctiveColor(17, 83, 149));
    CHECK(firstGradient->gradient().stops().stops().first().color == distinctiveColor(191, 37, 61));
    CHECK(realize.knownToBeOpaque(renderer));
    realize.setContainerContextForRenderer(renderer, { 41, 23 }, 1.75f);
    CHECK(realize.imageSize(&renderer, 1) == FloatSize(41, 23));
    CHECK(!realize.image(&renderer, { }, NullGraphicsContext()));
    CHECK(realize.image(nullptr, { 41, 23 }, NullGraphicsContext())->isNull());

    auto& cachedRenderer = rendererFor(document, "set");
    auto set = background(cachedRenderer);
    CHECK(set->isImageSet());
    CHECK(set->selectedImage() && set->selectedImage()->isCachedImage());
    CHECK(set->imageScaleFactor() == 2);
    CHECK(StyleCompose::StyleImageRenderer(set).imageSize(&cachedRenderer, 1) == FloatSize(13, 7));
    auto& crossRenderer = rendererFor(document, "cross");
    auto cross = background(crossRenderer);
    CHECK(cross->isCrossfadeImage());
    auto crossRealization = StyleCompose::StyleImageRenderer(cross);
    CHECK(crossRealization.imageSize(&crossRenderer, 1) == FloatSize(17, 10));
    CHECK(crossRealization.imageSize(&crossRenderer, 2) == FloatSize(34, 20));
    CHECK(crossRealization.image(&crossRenderer, { 51, 30 }, NullGraphicsContext()));
    auto& filterRenderer = rendererFor(document, "filter");
    auto filter = background(filterRenderer);
    CHECK(filter->isFilterImage());
    CHECK(StyleCompose::StyleImageRenderer(filter).image(&filterRenderer, { 13, 7 }, NullGraphicsContext()));
    auto& brokenRenderer = rendererFor(document, "broken");
    auto broken = background(brokenRenderer);
    CHECK(broken->errorOccurred());
    CHECK(!StyleCompose::StyleImageRenderer(broken).canRender(&brokenRenderer, 1));
    auto invalid = Style::InvalidImage::create();
    CHECK(!StyleCompose::StyleImageRenderer(invalid).canRender(&renderer, 1));
    CHECK(StyleCompose::StyleImageRenderer(invalid).image(&renderer, { 10, 10 }, NullGraphicsContext())->isNull());
    auto& plainRenderer = rendererFor(document, "plain");
    auto plain = background(plainRenderer);
    auto cachedRealization = StyleCompose::StyleImageRenderer(plain);
    cachedRealization.setContainerContextForRenderer(plainRenderer, { 37, 11 }, 1.75f);
    cachedRealization.setContainerContextForRenderer(renderer, { 19, 31 }, 2.25f);
    auto plainContextImage = cachedRealization.image(&plainRenderer, { 37, 11 }, NullGraphicsContext());
    auto otherContextImage = cachedRealization.image(&renderer, { 19, 31 }, NullGraphicsContext());
    CHECK(plainContextImage && otherContextImage);
    CHECK(plainContextImage->size() == FloatSize(37, 11));
    CHECK(otherContextImage->size() == FloatSize(19, 31));
    CHECK(cachedRealization.imageSize(&plainRenderer, 1) == FloatSize(37, 11));
    CHECK(cachedRealization.imageSize(&renderer, 1) == FloatSize(19, 31));
    std::puts("P8 realization: first-line/currentColor/scale, image-set selection, used container size, crossfade/filter, broken/invalid/null branches OK");
}

static void checkGeneratedNotifications(Document& document)
{
    auto plain = background(rendererFor(document, "plain"));
    auto cross = background(rendererFor(document, "cross"));
    auto filter = background(rendererFor(document, "filter"));
    Ref crossClientOwner = adoptRef(*new CountingClient);
    auto& crossClient = crossClientOwner.get();
    Ref filterClientOwner = adoptRef(*new CountingClient);
    auto& filterClient = filterClientOwner.get();
    cross->addClient(crossClient);
    cross->addClient(crossClient);
    filter->addClient(filterClient);
    RefPtr resource = plain->cachedImage();
    CHECK(resource && resource->resourceBuffer());
    RefPtr buffer = resource->resourceBuffer();
    resource->setForceUpdateImageDataEnabledForTesting(true);
    resource->updateBuffer(*buffer);
    CHECK(crossClient.notifications > 0);
    CHECK(filterClient.notifications > 0);
    CHECK(crossClient.lastImage == cross.ptr());
    CHECK(filterClient.lastImage == filter.ptr());
    CHECK(!crossClient.lastRect && !filterClient.lastRect);
    cross->removeClient(crossClient);
    CHECK(cross->hasClient(crossClient));
    unsigned before = crossClient.notifications;
    resource->updateBuffer(*buffer);
    CHECK(crossClient.notifications > before);
    cross->removeClient(crossClient);
    filter->removeClient(filterClient);
    before = crossClient.notifications;
    unsigned filterBefore = filterClient.notifications;
    resource->updateBuffer(*buffer);
    CHECK(crossClient.notifications == before);
    CHECK(filterClient.notifications == filterBefore);
    CHECK(!cross->hasClient(crossClient));
    CHECK(!filter->hasClient(filterClient));
    std::puts("P8 notifications: real resource update -> crossfade/filter -> neutral clients, counted add/remove OK");
}

// L4: paint and layout realization on a renderer that never subscribed to an image must not create its image
// client (nothing reads the identifier), and probing a cached image that cannot name an SVG resource must not
// allocate its render attachment.
static void checkNoWastedAllocation(Document& document)
{
    auto& gradientRenderer = rendererFor(document, "gradient");
    auto& bare = rendererFor(document, "bare");
    auto gradient = background(gradientRenderer);
    auto color = Style::ColorImage::create(Style::Color { distinctiveColor(71, 13, 223) });
    auto crossfade = background(rendererFor(document, "cross"));
    auto realizeGradient = StyleCompose::StyleImageRenderer(gradient);
    unsigned created = G4StyleImageClient::createdCount();
    CHECK(!bare.style().backgroundLayers().computedFirst().image().tryStyleImage());
    auto first = realizeGradient.image(&bare, { 41, 23 }, NullGraphicsContext(), false);
    auto firstLine = realizeGradient.image(&bare, { 41, 23 }, NullGraphicsContext(), true);
    CHECK(first && firstLine);
    auto colorImage = StyleCompose::StyleImageRenderer(color).image(&bare, { 9, 5 }, NullGraphicsContext());
    CHECK(colorImage && colorImage->size() == FloatSize(9, 5));
    (void)StyleCompose::StyleImageRenderer(color).knownToBeOpaque(bare);
    // Fixed-size generated image with a multiplier other than 1 reads the device scale factor only.
    auto unit = StyleCompose::StyleImageRenderer(crossfade).imageSize(&bare, 1);
    CHECK(StyleCompose::StyleImageRenderer(crossfade).imageSize(&bare, 2) == unit * 2);
    auto inputs = StyleCompose::StyleImageRenderer::inputsForRenderer(&bare);
    CHECK(inputs.style == &bare.style() && !inputs.client);
    CHECK(G4StyleImageClient::createdCount() == created);
    // The client is created only when a consumer asks for it.
    auto identifier = StyleCompose::StyleImageRenderer::clientIdentifierForRenderer(bare);
    CHECK(G4StyleImageClient::createdCount() == created + 1);
    CHECK(identifier == bare.styleImageClient().identifier());
    CHECK(G4StyleImageClient::createdCount() == created + 1);

    auto resource = background(rendererFor(document, "plain"))->cachedImage();
    CHECK(resource);
    Ref<Style::Image> pristine = Style::CachedImage::create(*resource);
    auto probe = StyleCompose::StyleImageRenderer(pristine);
    CHECK(!pristine->attachment());
    CHECK(probe.canRender(&bare, 1));
    CHECK(probe.isLoaded(&bare));
    CHECK(probe.currentFrameIsComplete(&bare));
    (void)probe.imageSize(&bare, 1);
    float width = 0, height = 0;
    FloatSize ratio;
    probe.computeIntrinsicDimensions(&bare, width, height, ratio);
    CHECK(width == 13 && height == 7);
    CHECK(probe.image(&bare, { 13, 7 }, NullGraphicsContext()));
    CHECK(!StyleCompose::StyleImageRenderer::renderSVGResource(downcast<Style::CachedImage>(pristine.get()), &bare));
    CHECK(!StyleCompose::StyleImageRenderer::legacyRenderSVGResource(downcast<Style::CachedImage>(pristine.get()), &bare));
    CHECK(!pristine->attachment());
    std::puts("P8 allocation: no renderer client from realization facts, no attachment from non-SVG cached probes OK");
}

static void checkResourceHandleRevalidation(Document& document)
{
    auto image = background(rendererFor(document, "plain"));
    RefPtr target = image->cachedImage();
    CHECK(target && target->inCache());
    auto validator = adoptRef(*new CachedImage(nullptr, PAL::SessionID::defaultSessionID(), nullptr));
    validator->setResourceToRevalidate(target.get());
    Ref<Style::Image> descriptor = Style::CachedImage::create(validator.get());
    auto value = CSSImageValue::create(validator.get());
    Ref clientOwner = adoptRef(*new CountingClient);
    auto& client = clientOwner.get();
    descriptor->addClient(client);
    CHECK(descriptor->cachedImage() == validator.ptr());
    CHECK(descriptor->hasClient(client));
    unsigned before = client.notifications;
    static_cast<CachedResource&>(validator.get()).switchClientsToRevalidatedResource();
    CHECK(descriptor->cachedImage() == target.get());
    CHECK(value->cachedImage() == target.get());
    CHECK(descriptor->hasClient(client));
    CHECK(client.notifications > before);
    CHECK(client.observedResource == target.get());
    CHECK(client.lastImage == target.get());
    descriptor->removeClient(client);
    CHECK(!descriptor->hasClient(client));
    validator->clearResourceToRevalidate();
    float width = -19;
    float height = -23;
    FloatSize ratio;
    descriptor->intrinsicDimensions(width, height, ratio);
    CHECK(width == 13 && height == 7);
    CHECK(ratio == FloatSize(13, 7));
    std::puts("P8 resources: CSSResourceSlot and descriptor handles, observer transfer, removal and intrinsic metadata after revalidation OK");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkDescriptorsAndLifetime();
    std::map<std::string, unsigned> requests;
    Margen::ResourceProvider provider;
    provider.userData = &requests;
    provider.resolve = [](void* data, const char* url, Margen::ResourceKind, Margen::ResourceResult* result) {
        auto& counts = *static_cast<std::map<std::string, unsigned>*>(data);
        ++counts[url];
        std::string address(url);
        static const std::string low = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" width="13" height="7"><rect width="13" height="7" fill="rgb(17,83,149)"/></svg>)SVG";
        static const std::string high = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" width="26" height="14"><rect width="26" height="14" fill="rgb(17,83,149)"/></svg>)SVG";
        static const std::string other = R"SVG(<svg xmlns="http://www.w3.org/2000/svg" width="29" height="19"><rect width="29" height="19" fill="rgb(191,37,61)"/></svg>)SVG";
        auto* content = address.ends_with("/lo.svg") ? &low : address.ends_with("/hi.svg") ? &high : address.ends_with("/other.svg") ? &other : nullptr;
        if (!content)
            return false;
        result->data = reinterpret_cast<const uint8_t*>(content->data());
        result->size = content->size();
        result->mimeType = "image/svg+xml";
        return true;
    };
    engine->setResourceProvider(provider);
    auto page = engine->createPage("g4-p8", 200, 200, 2);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style>
      body {margin:0} div {width:51px;height:30px}
      #gradient {color:rgb(17,83,149);background-image:linear-gradient(currentColor,currentColor)}
      #gradient::first-line {color:rgb(191,37,61)}
      #plain {background-image:url('/lo.svg')}
      #set {background-image:image-set(url('/lo.svg') 1x,url('/hi.svg') 2x)}
      #cross {background-image:-webkit-cross-fade(url('/lo.svg'),url('/other.svg'),25%)}
      #filter {background-image:filter(url('/lo.svg'),opacity(50%))}
      #broken {background-image:url('/missing.svg')}
    </style><div id="gradient">first line</div><div id="plain"></div><div id="set"></div><div id="cross"></div><div id="filter"></div><div id="broken"></div><div id="bare"></div>)HTML", "http://app.test/g4-p8"));
    page->layout();
    auto& document = documentForURL("http://app.test/g4-p8");
    checkFactsAndRealization(document);
    checkResourceHandleRevalidation(document);
    checkGeneratedNotifications(document);
    checkNoWastedAllocation(document);
    auto before = requests;
    for (unsigned i = 0; i < 3; ++i) {
        Margen::Bitmap bitmap;
        CHECK(page->paint(bitmap));
        CHECK(bitmap.width == 400 && bitmap.height == 400);
        CHECK(!bitmap.rgba.empty());
        page->layout();
    }
    CHECK(requests == before);
    CHECK(requests["http://app.test/lo.svg"] == 1);
    CHECK(requests["http://app.test/hi.svg"] == 1);
    CHECK(requests["http://app.test/other.svg"] == 1);
    CHECK(requests["http://app.test/missing.svg"] == 1);
    std::puts("P8 repeated layout/paint: resource requests remain cached, all plumbing GREEN");
    return 0;
}
