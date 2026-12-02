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
#include <WebCore/HTMLBodyElement.h>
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
// Compare both queries of the Element virtual with the guards they replace: ElementGeometry with
// elementWithSVGLayoutBox (Element.cpp), ResizeObservation with ResizeObservation::computeObservedSizes.
// The two guards differ for RenderSVGInline (<tspan>); the check keeps that distinction visible. With
// `lbse` the layer-based SVG engine setting is on (a runtime setting, set before the content is loaded):
// hasAssociatedSVGLayoutBox() is then false for every element, so both queries must be empty.
static RefPtr<WebCore::Document> findDocumentByURL(const char* url)
{
    RefPtr<WebCore::Document> document;
    WebCore::Page::forEachPage([&](WebCore::Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            document = frame->document();
    });
    return document;
}

static void checkSVGLayoutBoundingBoxes(Margen::Engine& engine, bool lbse)
{
    using WebCore::SVGLayoutBoxQuery;
    const char* url = lbse ? "http://app.test/svg-layout-boxes-lbse" : "http://app.test/svg-layout-boxes";
    auto page = engine.createPage(lbse ? "svg-layout-boxes-lbse" : "svg-layout-boxes", 320, 240);
    CHECK(page);
    static constexpr const char* markup = R"HTML(<p id="html">HTML</p>
        <svg id="outer" width="200" height="150" style="border:3px solid; padding:4px">
          <linearGradient id="gradient"><stop id="stop" offset="0" stop-color="red"/></linearGradient>
          <rect id="rect" x="10" y="20" width="30" height="40"/>
          <circle id="circle" cx="50" cy="50" r="10"/>
          <text x="10" y="90"><tspan id="span">SVG</tspan></text>
          <rect id="hidden" width="10" height="10" style="display:none"/>
        </svg>)HTML";
    CHECK(page->loadHTML(std::string("<!doctype html>") + (lbse ? "<body></body>" : markup), url));
    page->layout();
    RefPtr<WebCore::Document> document = findDocumentByURL(url);
    CHECK(document);
    if (lbse) {
        // loadHTML builds a new WebCore page with the defaults each time, so LBSE (a runtime setting) is turned on
        // afterwards and the SVG is created with innerHTML: those elements get the layer-based renderers.
        bool found = false;
        WebCore::Page::forEachPage([&](WebCore::Page& corePage) {
            auto* frame = corePage.localMainFrame();
            if (frame && frame->document() == document.get()) {
                corePage.settings().setLayerBasedSVGEngineEnabled(true);
                found = true;
            }
        });
        CHECK(found);
        CHECK(document->body());
        CHECK(!document->body()->setInnerHTML(WTF::String::fromUTF8(markup)).hasException());
        document->updateLayout();
    }
    CHECK(document->settings().layerBasedSVGEngineEnabled() == lbse);
    auto element = [&](const char* id) -> WebCore::Element& {
        auto result = document->getElementById(WTF::AtomString(WTF::String::fromUTF8(id)));
        CHECK(result);
        // The document owns the element for the rest of the check; return it without the local RefPtr.
        WebCore::Element* raw = result.get();
        return *raw;
    };
    for (const char* id : { "outer", "span", "gradient", "stop", "rect", "circle", "hidden", "html" }) {
        auto& current = element(id);
        auto* svg = dynamicDowncast<WebCore::SVGElement>(current);
        // The guards as they are written today at their call sites.
        bool elementGeometryGuard = svg && svg->hasAssociatedSVGLayoutBox() && !svg->renderer()->isRenderSVGInline();
        bool resizeObservationGuard = svg && svg->hasAssociatedSVGLayoutBox();
        auto geometry = current.svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry);
        auto observation = current.svgLayoutBoundingBox(SVGLayoutBoxQuery::ResizeObservation);
        CHECK(geometry.has_value() == elementGeometryGuard);
        CHECK(observation.has_value() == resizeObservationGuard);
        if (elementGeometryGuard)
            CHECK(*geometry == svg->getBoundingBox());
        if (resizeObservationGuard)
            CHECK(*observation == svg->getBoundingBox());
        if (lbse) {
            CHECK(!geometry);
            CHECK(!observation);
        }
    }
    if (lbse) {
        // The SVG really has layer-based renderers (not the legacy root), and the rect has one.
        CHECK(element("outer").renderer() && !element("outer").renderer()->isLegacyRenderSVGRoot());
        CHECK(element("rect").renderer());
        std::puts("SV plumbing PASS: LBSE on: both svgLayoutBoundingBox queries are empty for every element, like the guards");
        return;
    }
    // Legacy engine: outer <svg> is a LegacyRenderSVGRoot, <tspan> a RenderSVGInline.
    CHECK(element("outer").renderer()->isLegacyRenderSVGRoot());
    CHECK(!element("outer").svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry));
    CHECK(!element("outer").svgLayoutBoundingBox(SVGLayoutBoxQuery::ResizeObservation));
    CHECK(element("span").renderer() && element("span").renderer()->isRenderSVGInline());
    CHECK(!element("span").svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry));
    CHECK(element("span").svgLayoutBoundingBox(SVGLayoutBoxQuery::ResizeObservation));
    for (const char* id : { "gradient", "stop" }) {
        for (auto query : { SVGLayoutBoxQuery::ElementGeometry, SVGLayoutBoxQuery::ResizeObservation }) {
            auto bounds = element(id).svgLayoutBoundingBox(query);
            CHECK(bounds && !*bounds);
        }
    }
    for (auto query : { SVGLayoutBoxQuery::ElementGeometry, SVGLayoutBoxQuery::ResizeObservation }) {
        auto rect = element("rect").svgLayoutBoundingBox(query);
        CHECK(rect && *rect);
        CHECK(**rect == WebCore::FloatRect(10, 20, 30, 40));
        auto circle = element("circle").svgLayoutBoundingBox(query);
        CHECK(circle && *circle);
        CHECK(**circle == WebCore::FloatRect(40, 40, 20, 20));
        CHECK(!element("hidden").svgLayoutBoundingBox(query));
        CHECK(!element("html").svgLayoutBoundingBox(query));
    }
    CHECK(!element("hidden").renderer());
    std::puts("SV plumbing PASS: both svgLayoutBoundingBox queries match their guards (legacy engine); the <tspan> difference is explicit");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkSVGLayoutBoundingBoxes(*engine, false);
    checkSVGLayoutBoundingBoxes(*engine, true);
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
