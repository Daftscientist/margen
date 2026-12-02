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
#include "AttributeChangeInvalidation.h"
#include "CSSFontSelector.h"
#include "ComputedStyleFacts.h"
#include "ComputedStyleHandle.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "DocumentInlines.h"
#include "ElementData.h"
#include "ElementInlines.h"
#include "ElementTraversal.h"
#include "HTMLNames.h"
#include "NodeRenderStyle.h"
#include "PseudoClassChangeInvalidation.h"
#include "ShadowRoot.h"
#include "ShadowRootInit.h"
#include "StyleChangeInvalidation.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDOMServices.h"
#include "StyleDocumentScope.h"
#include "TreeScopeStyleSheets.h"
#include <cstdio>
#include <optional>
#include <tuple>
#include <cstdlib>
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)

// G3 IS: the style layer is registered with the DOM, and the dom RAII invalidation scopes
// (dom/StyleChangeInvalidation.h) invalidate exactly the elements the Style:: classes invalidate.
using StyleInvalidationSnapshot = Vector<std::tuple<WebCore::Element*, uint8_t, bool>>;

static void appendStyleInvalidationState(WebCore::ContainerNode& root, StyleInvalidationSnapshot& snapshot)
{
    for (RefPtr element = WebCore::ElementTraversal::firstWithin(root); element; element = WebCore::ElementTraversal::next(*element, &root)) {
        snapshot.append({ element.get(), static_cast<uint8_t>(element->styleValidity()), element->childNeedsStyleRecalc() });
        if (RefPtr shadowRoot = element->shadowRoot())
            appendStyleInvalidationState(*shadowRoot, snapshot);
    }
}

static StyleInvalidationSnapshot styleInvalidationSnapshot(WebCore::Document& document)
{
    StyleInvalidationSnapshot snapshot;
    appendStyleInvalidationState(document, snapshot);
    return snapshot;
}

static bool isInvalidated(const StyleInvalidationSnapshot& snapshot, const WebCore::Element& element)
{
    for (auto& [snapshotElement, validity, childNeedsStyleRecalc] : snapshot) {
        if (snapshotElement == &element)
            return validity != static_cast<uint8_t>(WebCore::Style::Validity::Valid);
    }
    return false;
}

// Runs a change from a clean style state and returns which elements it left invalidated.
template<typename Change>
static StyleInvalidationSnapshot invalidationAfter(WebCore::Document& document, Change&& change)
{
    document.updateStyleIfNeeded();
    for (auto& [element, validity, childNeedsStyleRecalc] : styleInvalidationSnapshot(document))
        CHECK(validity == static_cast<uint8_t>(WebCore::Style::Validity::Valid) && !childNeedsStyleRecalc);
    change();
    return styleInvalidationSnapshot(document);
}

static void checkStyleLayer(Margen::Engine& engine)
{
    auto page = engine.createPage("g3-style-layer", 320, 240);
    CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>[data-on] + p { color: red } [data-on] ~ div span { color: blue }</style>"
        "<div id='a'></div><p id='p'>p</p><div><span id='s'>s</span></div><div id='host'></div>", "http://app.test/g3-style"));
    page->layout();
    RefPtr<WebCore::Document> document;
    WebCore::Page::forEachPage([&](WebCore::Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8("http://app.test/g3-style")) {
            CHECK(!document);
            document = frame->document();
        }
    });
    CHECK(document);

    auto& styleLayer = WebCore::DOMLayerRegistry::style();
    CHECK(&styleLayer == static_cast<WebCore::DOMStyleLayer*>(&WebCore::StyleDOMServices::singleton()));
    CHECK(&styleLayer.documentStyleSheets(*document) == static_cast<WebCore::TreeScopeStyleSheets*>(&document->styleScope()));
    CHECK(&styleLayer.documentStyleSheetSet(*document) == static_cast<WebCore::DocumentStyleSheets*>(&document->styleScope()));
    CHECK(styleLayer.createDocumentExtension(*document));

    RefPtr a = document->getElementById(AtomString("a"_s));
    RefPtr p = document->getElementById(AtomString("p"_s));
    RefPtr s = document->getElementById(AtomString("s"_s));
    RefPtr host = document->getElementById(AtomString("host"_s));
    CHECK(a && p && s && host);

    // A shadow tree whose style depends on the host's :hover: a :hover change on the host invalidates the host's
    // subtree whatever the host's state (PseudoClassChangeInvalidation::computeInvalidation).
    WebCore::ShadowRootInit shadowRootInit { };
    shadowRootInit.mode = WebCore::ShadowRootMode::Open;
    auto shadowRoot = host->attachShadow(shadowRootInit);
    CHECK(!shadowRoot.hasException());
    Ref<WebCore::ShadowRoot> root = shadowRoot.releaseReturnValue();
    Ref shadowStyle = document->createElement(WebCore::HTMLNames::styleTag, false);
    shadowStyle->setTextContent(":host(:hover) span { color: green }"_s);
    CHECK(!root->appendChild(shadowStyle.get()).hasException());
    CHECK(!root->appendChild(document->createElement(WebCore::HTMLNames::spanTag, false).get()).hasException());

    using PseudoClass = WebCore::CSSSelector::PseudoClass;
    auto expectSame = [&](const StyleInvalidationSnapshot& oldClass, const StyleInvalidationSnapshot& domClass, const WebCore::Element& mustBeInvalidated) {
        CHECK(isInvalidated(oldClass, mustBeInvalidated));
        CHECK(oldClass == domClass);
    };

    // The four PseudoClassChangeInvalidation forms.
    expectSame(invalidationAfter(*document, [&] { WebCore::Style::PseudoClassChangeInvalidation invalidation(*host, PseudoClass::Hover, true); }),
        invalidationAfter(*document, [&] { WebCore::PseudoClassChangeInvalidation invalidation(*host, PseudoClass::Hover, true); }), *host);
    expectSame(invalidationAfter(*document, [&] { WebCore::Style::PseudoClassChangeInvalidation invalidation(*host, PseudoClass::Hover, WebCore::Style::PseudoClassChangeInvalidation::AnyValue); }),
        invalidationAfter(*document, [&] { WebCore::PseudoClassChangeInvalidation invalidation(*host, PseudoClass::Hover, WebCore::PseudoClassChangeInvalidation::AnyValue); }), *host);
    expectSame(invalidationAfter(*document, [&] { WebCore::Style::PseudoClassChangeInvalidation invalidation(*host, { { PseudoClass::Hover, true }, { PseudoClass::Active, true } }); }),
        invalidationAfter(*document, [&] { WebCore::PseudoClassChangeInvalidation invalidation(*host, { { PseudoClass::Hover, true }, { PseudoClass::Active, true } }); }), *host);
    expectSame(invalidationAfter(*document, [&] { WebCore::Style::PseudoClassChangeInvalidation invalidation(*host, { PseudoClass::Hover, PseudoClass::Active }, WebCore::Style::PseudoClassChangeInvalidation::AnyValue); }),
        invalidationAfter(*document, [&] { WebCore::PseudoClassChangeInvalidation invalidation(*host, { PseudoClass::Hover, PseudoClass::Active }, WebCore::PseudoClassChangeInvalidation::AnyValue); }), *host);

    // An attribute change with the attribute really changing inside the scope (written to the element data
    // directly, so that nothing but the scope under test invalidates), then removed again the same way.
    WebCore::QualifiedName dataOn { nullAtom(), AtomString("data-on"_s), nullAtom() };
    auto setDataOn = [&] { a->ensureUniqueElementData().addAttribute(dataOn, AtomString("1"_s)); };
    auto clearDataOn = [&] {
        auto& data = a->ensureUniqueElementData();
        data.removeAttributeAt(data.findAttributeIndexByName(dataOn));
    };
    auto oldAttribute = invalidationAfter(*document, [&] {
        WebCore::Style::AttributeChangeInvalidation invalidation(*a, dataOn, nullAtom(), AtomString("1"_s));
        setDataOn();
    });
    clearDataOn();
    auto domAttribute = invalidationAfter(*document, [&] {
        WebCore::AttributeChangeInvalidation invalidation(*a, dataOn, nullAtom(), AtomString("1"_s));
        setDataOn();
    });
    clearDataOn();
    expectSame(oldAttribute, domAttribute, *p);
    CHECK(isInvalidated(domAttribute, *s));

    // Two scopes that end in the opposite order from a stack's (the pool is not a stack).
    auto oldInterleaved = invalidationAfter(*document, [&] {
        std::optional<WebCore::Style::AttributeChangeInvalidation> attribute;
        std::optional<WebCore::Style::PseudoClassChangeInvalidation> hover;
        attribute.emplace(*a, dataOn, nullAtom(), AtomString("1"_s));
        hover.emplace(*host, PseudoClass::Hover, true);
        setDataOn();
        attribute.reset();
        hover.reset();
    });
    clearDataOn();
    auto domInterleaved = invalidationAfter(*document, [&] {
        std::optional<WebCore::AttributeChangeInvalidation> attribute;
        std::optional<WebCore::PseudoClassChangeInvalidation> hover;
        attribute.emplace(*a, dataOn, nullAtom(), AtomString("1"_s));
        hover.emplace(*host, PseudoClass::Hover, true);
        setDataOn();
        attribute.reset();
        hover.reset();
    });
    clearDataOn();
    expectSame(oldInterleaved, domInterleaved, *p);
    CHECK(isInvalidated(domInterleaved, *host));

    // Computed-style facts read the same getters; handles give their style back to the style layer.
    document->updateStyleIfNeeded();
    auto* pStyle = p->renderStyle();
    CHECK(pStyle);
    auto& facts = styleLayer.facts();
    CHECK(facts.display(*pStyle) == pStyle->display());
    CHECK(facts.isVisibilityVisible(*pStyle) == (pStyle->visibility() == WebCore::Visibility::Visible));
    CHECK(facts.writingMode(*pStyle) == pStyle->writingMode());
    CHECK(facts.unicodeBidi(*pStyle) == pStyle->unicodeBidi());
    CHECK(&facts.fontCascade(*pStyle) == &pStyle->fontCascade());
    CHECK(facts.visitedDependentColorApplyingColorFilter(*pStyle) == pStyle->visitedDependentColorApplyingColorFilter());
    {
        WebCore::ComputedStyleHandle handle(WebCore::Style::ComputedStyle::clonePtr(*pStyle).release());
        CHECK(handle);
    }
    RefPtr<WebCore::FontSelector> fontSelector = styleLayer.createFontSelector(*document);
    CHECK(fontSelector && fontSelector.get() != static_cast<WebCore::FontSelector*>(&document->fontSelector()));
    fontSelector = nullptr;

    document = nullptr;
    page.reset();
    std::puts("G3 style layer PASS: registry, stylesheet collections, invalidation parity, facts, handles");
}
int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkStyleLayer(*engine);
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
