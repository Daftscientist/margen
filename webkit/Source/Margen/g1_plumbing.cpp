// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Internal G1 service parity and lifetime checks. Build/run margen_g1_plumbing.
// Legacy accessors intentionally serve as the parity oracle during P1-P8.

#include "config.h"
#include "margen/margen.h"
#include <WebCore/AXObjectCache.h>
#include <WebCore/BrowsingContext.h>
#include <WebCore/CachedResourceLoader.h>
#include <WebCore/Chrome.h>
#include <WebCore/ChromeClient.h>
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/FocusController.h>
#include <WebCore/Document.h>
#include <WebCore/DocumentPage.h>
#include <WebCore/DocumentResourceLoader.h>
#include <WebCore/DocumentServicesProvider.h>
#include <WebCore/DocumentView.h>
#include <WebCore/DocumentWindow.h>
#include <WebCore/DocumentUIClient.h>
#include <WebCore/DocumentInteraction.h>
#include <WebCore/FrameSelection.h>
#include <WebCore/FrameDestructionObserverInlines.h>
#include <WebCore/FrameViewHost.h>
#include <WebCore/LocalDOMWindow.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/LocalFrameView.h>
#include <WebCore/Page.h>
#include <WebCore/ScrollingCoordinator.h>
#include <WebCore/StyleEnvironment.h>
#include <WebCore/RenderObject.h>
#include <WebCore/SVGElement.h>
#include <WebCore/Settings.h>
#include <cstdio>
#include <cstdlib>
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
// Compare the new virtual through Element with the existing guarded Element geometry path.
// ResizeObservation currently lacks Element's RenderSVGInline exclusion: keep that distinction
// visible here so its consumer migration cannot silently assume the old guards were identical.
static void checkSVGLayoutBoundingBoxes(Margen::Engine& engine)
{
    auto page = engine.createPage("svg-layout-boxes", 320, 240);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><p id="html">HTML</p>
        <svg id="outer" width="200" height="150" style="border:3px solid; padding:4px">
          <linearGradient id="gradient"><stop id="stop" offset="0" stop-color="red"/></linearGradient>
          <rect id="rect" x="10" y="20" width="30" height="40"/>
          <text x="10" y="90"><tspan id="span">SVG</tspan></text>
          <g id="hidden" style="display:none"><rect width="10" height="10"/></g>
        </svg>)HTML", "http://app.test/svg-layout-boxes"));
    page->layout();
    RefPtr<WebCore::Document> document;
    WebCore::Page::forEachPage([&](WebCore::Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8("http://app.test/svg-layout-boxes"))
            document = frame->document();
    });
    CHECK(document);
    CHECK(!document->settings().layerBasedSVGEngineEnabled());
    auto element = [&](const char* id) -> WebCore::Element& {
        auto result = document->getElementById(WTF::AtomString(WTF::String::fromUTF8(id)));
        CHECK(result);
        return *result;
    };
    for (const char* id : { "outer", "span", "gradient", "stop", "rect", "hidden", "html" }) {
        auto& current = element(id);
        auto actual = current.svgLayoutBoundingBox();
        auto* svg = dynamicDowncast<WebCore::SVGElement>(current);
        bool oldElementGuard = svg && svg->hasAssociatedSVGLayoutBox() && !svg->renderer()->isRenderSVGInline();
        CHECK(actual.has_value() == oldElementGuard);
        if (oldElementGuard)
            CHECK(*actual == svg->getBoundingBox());
        // The ResizeObserver guard agrees except for SVG inline renderers.
        bool oldResizeGuard = svg && svg->hasAssociatedSVGLayoutBox();
        CHECK(oldResizeGuard == (actual.has_value() || (svg && svg->renderer() && svg->renderer()->isRenderSVGInline())));
        if (actual)
            CHECK(*actual == svg->getBoundingBox());
    }
    CHECK(element("outer").renderer()->isLegacyRenderSVGRoot());
    CHECK(!element("outer").svgLayoutBoundingBox());
    CHECK(element("span").renderer() && element("span").renderer()->isRenderSVGInline());
    CHECK(!element("span").svgLayoutBoundingBox());
    for (const char* id : { "gradient", "stop" }) {
        auto bounds = element(id).svgLayoutBoundingBox();
        CHECK(bounds && !*bounds);
    }
    auto bounds = element("rect").svgLayoutBoundingBox();
    CHECK(bounds && *bounds);
    CHECK(**bounds == WebCore::FloatRect(10, 20, 30, 40));
    CHECK(!element("hidden").renderer());
    CHECK(!element("hidden").svgLayoutBoundingBox());
    CHECK(!element("html").svgLayoutBoundingBox());
    std::puts("SV plumbing PASS: three-state SVG layout bounds match guarded geometry; ResizeObserver inline guard difference explicit");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkSVGLayoutBoundingBoxes(*engine);
    auto page = engine->createPage("g1-plumbing", 320, 240);
    CHECK(page);
    CHECK(page->loadHTML("<!doctype html><p>Hello <b>interfaces</b></p><input id='field' value='abc'>", "http://app.test/g1"));
    page->layout();
    RefPtr<WebCore::Document> document;
    WebCore::Page::forEachPage([&](WebCore::Page& corePage) {
        // MargenChromeClient inherits EmptyChromeClient, so Margen pages also
        // count as utility pages. Identify this test's document by its URL.
        auto* frame = corePage.localMainFrame();
        if (!frame || !frame->document() || frame->document()->url().string() != WTF::String::fromUTF8("http://app.test/g1"))
            return;
        CHECK(!document);
        document = frame->document();
        CHECK(document->hasHost());
        CHECK(document->host() == &frame->services());
        CHECK(document->styleEnvironment() == static_cast<WebCore::StyleEnvironment*>(&frame->services()));
        CHECK(document->uiClient() == static_cast<WebCore::DocumentUIClient*>(&frame->services()));
        CHECK(document->interaction() == static_cast<WebCore::DocumentInteraction*>(&frame->services()));
        CHECK(document->frameView() == frame->view());
        CHECK(document->uiClient()->shouldNotifyOnFormChanges() == corePage.chrome().client().shouldNotifyOnFormChanges());
        CHECK(document->interaction()->isPageActive() == corePage.focusController().isActive());
        CHECK(document->interaction()->isPageFocused() == corePage.focusController().isFocused());
        RefPtr<WebCore::ResourceRequester> requester = &document->resourceRequester();
        CHECK(requester->imagesEnabled() == document->cachedResourceLoader().imagesEnabled());
        RefPtr<WebCore::WindowServices> window = document->windowServices();
        CHECK(window->hasTransientActivation() == document->window()->hasTransientActivation());
        CHECK(&document->resourceRequester() == static_cast<WebCore::ResourceRequester*>(&document->cachedResourceLoader()));
        CHECK(document->windowServices());
        CHECK(&document->windowServices()->eventTarget() == static_cast<WebCore::EventTarget*>(document->window()));
        CHECK(document->windowEventTarget() == static_cast<WebCore::EventTarget*>(document->window()));
        CHECK(&document->editing().selection() == &document->selection().selection());
        CHECK(document->editing().isFocusedAndActive() == document->selection().isFocusedAndActive());
        CHECK(document->styleEnvironment()->pageZoomFactor() == frame->pageZoomFactor());
        CHECK(document->styleEnvironment()->deviceScaleFactor() == corePage.deviceScaleFactor());
        CHECK(document->host()->mainFrameDocument() == document.get());
        CHECK(document->host()->hasHadUserInteraction() == frame->hasHadUserInteraction());
        auto& context = static_cast<WebCore::BrowsingContext&>(*frame);
        CHECK(context.contentDocument() == document.get());
        CHECK(context.contentFrameView() == document->frameView());
        CHECK(context.browsingContextID() == frame->frameID());
        auto& view = *frame->view();
        auto& host = view.host();
        CHECK(host.isMainFrame());
        CHECK(host.ownerRenderer() == frame->ownerRenderer());
        CHECK(host.pageHeaderHeight() == view.headerHeight());
        CHECK(host.pageFooterHeight() == view.footerHeight());
        CHECK(host.obscuredContentInsets(WebCore::InsetType::WebCoreInset) == view.obscuredContentInsets());
        CHECK(host.scrollbarAvoidanceCornerRadii() == view.scrollbarAvoidanceCornerRadii());
        CHECK(host.visibleContentScaleFactor() == view.visibleContentScaleFactor());
        CHECK(host.deviceScaleFactor() == corePage.deviceScaleFactor());
        if (auto* coordinator = corePage.scrollingCoordinator()) {
            RefPtr<WebCore::ScrollingNodeRegistry> registry = host.scrollingNodeRegistry();
            CHECK(registry.get() == static_cast<WebCore::ScrollingNodeRegistry*>(coordinator));
            CHECK(host.scrollingNodeRegistry()->coordinatesScrollingForFrameView(*document->frameView()) == coordinator->coordinatesScrollingForFrameView(view));
        }
        CHECK(WebCore::DocumentServicesProvider::nonUtilityPageCount() == WebCore::Page::nonUtilityPageCount());
    });
    CHECK(document);
    CHECK(!page->accessibilityTree().empty());
    CHECK(WebCore::AXNotificationSink::accessibilityEnabled() == WebCore::AXObjectCache::accessibilityEnabled());
    CHECK(document->axSink() == static_cast<WebCore::AXNotificationSink*>(document->existingAXObjectCache()));
    CHECK(document->ensureAXSink() == static_cast<WebCore::AXNotificationSink*>(document->axObjectCache()));
    CHECK(WebCore::DocumentServicesProvider::nullStyleEnvironment().pageZoomFactor() == 1);
    CHECK(WebCore::DocumentServicesProvider::nullStyleEnvironment().deviceScaleFactor() == 1);
    RefPtr<WebCore::Document> previousDocument = document;
    CHECK(page->loadHTML("<!doctype html><p>Replacement</p>", "http://app.test/replacement"));
    CHECK(!previousDocument->hasHost());
    document = nullptr;
    WebCore::Page::forEachPage([&](WebCore::Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8("http://app.test/replacement")) {
            CHECK(!document);
            document = frame->document();
        }
    });
    CHECK(document && document->hasHost());
    RefPtr<WebCore::DocumentHost> protectedHost = document->host();
    WeakPtr<WebCore::DocumentHost> weakHost = protectedHost;
    RefPtr<WebCore::BrowsingContext> protectedContext = document->frame();
    WeakPtr<WebCore::BrowsingContext> weakContext = protectedContext;
    page.reset();
    CHECK(!document->hasHost());
    CHECK(weakHost && weakContext);
    protectedHost = nullptr;
    CHECK(weakHost && weakContext);
    protectedContext = nullptr;
    CHECK(!weakHost && !weakContext);
    CHECK(WebCore::DocumentServicesProvider::nonUtilityPageCount() == 0);
    std::puts("G1 plumbing PASS: service identity, view geometry, AX, registry, replacement and host lifetime");
}
