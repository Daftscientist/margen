// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Internal G1 service parity and lifetime checks. Build/run margen_g1_plumbing.
// Legacy accessors intentionally serve as the parity oracle during P1-P8.

#include "config.h"
#include "Comment.h"
#include "NodeRendererInlines.h"
#include "PositionLayout.h"
#include "TextControlEditing.h"
#include "ResizeObservation.h"
#include "ResizeObserverBoxOptions.h"
#include "StyleZoomPrimitivesInlines.h"
#include "StyleRenderValueOverloads.h"
#include "DOMMatrix.h"
#include "DOMStyleLayer.h"
#include "IntersectionObserver.h"
#include "Settings.h"
#include "IntersectionObserverCallback.h"
#include "IntersectionObserverEntry.h"
#include "DocumentMarkers.h"
#include "DocumentMarkerController.h"
#include "DocumentMarker.h"
#include "Text.h"
#include "ViewTransition.h"
#include "RenderViewTransition.h"
#include "ConstantPropertyMap.h"
#include "StyleCustomProperty.h"
#include "margen/margen.h"
#include <WebCore/AXObjectCache.h>
#include <WebCore/AXObjectCacheDocument.h>
#include <WebCore/BrowsingContext.h>
#include <WebCore/CachedImageClient.h>
#include <WebCore/CachedResourceLoader.h>
#include <WebCore/DocumentLoader.h>
#include <WebCore/FrameLoadRequest.h>
#include <WebCore/ResourceError.h>
#include <WebCore/SubresourceLoader.h>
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
#include <WebCore/KeepaliveRequestTracker.h>
#include <WebCore/RequestOrigin.h>
#include <WebCore/ResourceLoadDriver.h>
#include <WebCore/ResourceLoadHandle.h>
#include <WebCore/SVGImageCacheHandle.h>
#include "HTMLImageElement.h"
#include "OriginAccessPatterns.h"
#include "SecurityOrigin.h"
#include "CachePolicy.h"
#include "CachedFont.h"
#include "CachedResourceRequest.h"
#include "CrossOriginAccessControl.h"
#include "FrameLoader.h"
#include "AttributeChangeInvalidation.h"
#include "CSSComputedStyleDeclaration.h"
#include "CSSParserContextForDocument.h"
#include "CSSPropertyNames.h"
#include "DOMMarkupLayer.h"
#include "ExtensionStyleSheets.h"
#include "FormControlTheme.h"
#include "HTMLDocumentParser.h"
#include "HTMLInputElement.h"
#include "HTMLLinkElement.h"
#include "CSSStyleSheet.h"
#include "ProcessingInstruction.h"
#include "InputType.h"
#include "UserGestureIndicator.h"
#include "HTMLSlotElement.h"
#include "HTMLStyleElement.h"
#include "NodeList.h"
#include "SelectorMatchSupport.h"
#include "SegmentedString.h"
#include "StyleResolver.h"
#include "StyleScopeRuleSets.h"
#include "StyleSheetContents.h"
#include "StyleSheetList.h"
#include "StyledElement.h"
#include "XMLDocumentParser.h"
#include "DocumentAnimationExtension.h"
#include "DocumentExtension.h"
#include "EventListener.h"
#include "MediaQueryEvaluator.h"
#include "MediaQueryParser.h"
#include "RenderWidget.h"
#include "SVGDocumentExtensions.h"
#include "SVGElement.h"
#include "ShadowRoot.h"
#include "SizesAttributeParser.h"
#include "WidgetHierarchyUpdatesScope.h"
#include "CSSFontSelector.h"
#include "ComputedStyleFacts.h"
#include "ComputedStyleHandle.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "DOMAnimationLayer.h"
#include "DOMStyleLayer.h"
#include "DOMRect.h"
#include "DOMRectList.h"
#include "DocumentLayoutQueries.h"
#include "Editing.h"
#include "EditingLayout.h"
#include "EditingInlines.h"
#include "EditingLayoutQueries.h"
#include "Position.h"
#include "PositionIterator.h"
#include "TextIterator.h"
#include "VisiblePosition.h"
#include "VisibleSelection.h"
#include "VisibleUnits.h"
#include "CustomStyleKind.h"
#include "ElementRendererKind.h"
#include "FormControlRendererOperations.h"
#include "FormControlTheme.h"
#include "HTMLSelectElement.h"
#include "PlatformRenderTheme.h"
#include "RenderBlockFlow.h"
#include "RenderButton.h"
#include "RenderInline.h"
#include "HTMLInputElement.h"
#include "RenderListBox.h"
#include "RenderSearchField.h"
#include "RenderMenuList.h"
#include "RenderMeter.h"
#include "RenderProgress.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "StyleCustomStyleResolvers.h"
#include "DocumentExtension.h"
#include "RenderImage.h"
#include "RenderImageResource.h"
#include "StyleCustomStyleResolvers+TextControls.h"
#include <WebCore/DocumentUpdateDriver.h>
#include "StyleDocumentExtension.h"
#include "RenderDocumentExtension.h"
#include "RenderView.h"
#include "DocumentAnimationExtension.h"
#include "DocumentTimeline.h"
#include "EventNames.h"
#include "MouseEvent.h"
#include "MouseEventInit.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderCombineText.h"
#include "RenderLayer.h"
#include "RenderSVGInlineText.h"
#include "RendererHandle.h"
#include "SVGDOMNamespace.h"
#include "SVGElementTypeHelpers.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleKeywordColor.h"
#include "SVGStopElement.h"
#include "SVGResourceElementClient.h"
#include "LegacyRenderSVGResourceContainer.h"
#include "SVGNames.h"
#include "HTMLNames.h"
#include "SVGFilterPrimitiveStandardAttributes.h"
#include "DOMImplementation.h"
#include "XMLDocument.h"
#include "SVGGraphicsElement.h"
#include "SVGGeometryElement.h"
#include "RenderSVGDOMUpdates.h"
#include "CachedImage.h"
#include "ElementRendererFactory.h"
#include "RenderTreePosition.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "RenderElement.h"
#include "ElementRendererUpdate.h"
#include "ElementRendererKind.h"
#include "DOMSVGLayers.h"
#include "CSSValueKeywords.h"
#include "AffineTransform.h"
#include "SimpleRange.h"
#include "WindowServices.h"
#include <WebCore/LocalFrameViewBase.h>
#include <WebCore/Range.h>
#include "DocumentInlines.h"
#include "ElementData.h"
#include "HTMLAreaElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLHeadElement.h"
#include "HTMLImageElement.h"
#include "HTMLOListElement.h"
#include "HTMLTableCellElement.h"
#include "RenderElementInlines.h"
#include "RenderLineBreak.h"
#include "RenderListItem.h"
#include "RenderTable.h"
#include "RenderTableCell.h"
#include "RenderTableCol.h"
#include "RenderPtr.h"
#include "RenderTreePosition.h"
#include "RenderWidget.h"
#include "ElementInlines.h"
#include "ElementTraversal.h"
#include "HTMLNames.h"
#include "NodeRenderStyle.h"
#include "PseudoClassChangeInvalidation.h"
#include "ShadowRoot.h"
#include "ShadowRootInit.h"
#include "StyleChangeInvalidation.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleDOMServices.h"
#include "StyleDocumentScope.h"
#include "TreeScopeStyleSheets.h"
#include "UserActionElementSet.h"
#include <array>
#include <cmath>
#include <WebCore/RenderObject.h>
#include <WebCore/SVGElement.h>
#include <WebCore/Settings.h>
#include <cstdio>
#include <optional>
#include <string>
#include <tuple>
#include <cstdlib>
#include "CustomStyleKind.h"
#include "DOMFormData.h"
#include "DateTimeFieldElement.h"
#include "ElementRendererKind.h"
#include "ElementRendererUpdate.h"
#include "FormControlTheme.h"
#include "FormListedElement.h"
#include <wtf/text/StringToIntegerConversion.h>
#include "HTMLInputElement.h"
#include "HTMLTextAreaElement.h"
#include "BeforeTextInsertedEvent.h"
#include "EditingStyle.h"
#include "FragmentDirectiveRangeFinder.h"
#include "FragmentDirectiveUtilities.h"
#include "HTMLDivElement.h"
#include "Modules/highlight/Highlight.h"
#include "Modules/highlight/HighlightRegistry.h"
#include "ImageOverlay.h"
#include "SelectionRestorationMode.h"
#include "StaticRange.h"
#include "RenderedDocumentMarker.h"
#include "WritingDirection.h"
#include "InlineIteratorLineBox.h"
#include "NodeTraversal.h"
#include "RenderBlockFlow.h"
#include "RenderBox.h"
#include "RenderSearchField.h"
#include "RenderTheme.h"
#include "SliderThumbElement.h"
#include "StyleCustomStyleResolvers+TextControls.h"
#include "TextControlInnerElements.h"
#include <pal/text/TextEncoding.h>
#include "DistantLightSource.h"
#include "FEBlend.h"
#include "FEColorMatrix.h"
#include "FEComponentTransfer.h"
#include "FEComposite.h"
#include "FEDiffuseLighting.h"
#include "FEDisplacementMap.h"
#include "FEDropShadow.h"
#include "FEFlood.h"
#include "FEGaussianBlur.h"
#include "FEMerge.h"
#include "FEMorphology.h"
#include "FEOffset.h"
#include "FESpecularLighting.h"
#include "FETile.h"
#include "FETurbulence.h"
#include "HitTestRequest.h"
#include "GraphicsContext.h"
#include "HitTestRequestStyle.h"
#include "InlineRunAndOffset.h"
#include "NullPaintBackend.h"
#include "PaintBackend.h"
#include "PathBackend.h"
#include "Path.h"
#include "PathSkia.h"
#include "PositionIterator.h"
#include "PositionLayout.h"
#include "RenderViewOf.h"
#include "SourceAlpha.h"
#include "SVGTextContentElement.h"
#include "SourceGraphic.h"
#include "StyleDocumentScope.h"
#include "VisibleSelectionLayout.h"
#include "VisibleUnits.h"
#include "CachedResourceLoader.h"
#include "FormSubmissionAttributes.h"
#include "HTMLFormElement.h"
#include "LinkLoaderHandle.h"
#include "LocalDOMWindow.h"
#include "Range.h"
#include "SVGPathFromElement.h"
#include "SVGShapePath.h"
#include <WebCore/HighlightRegistry.h>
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

static void expectCleanStyle(WebCore::Document& document)
{
    document.updateStyleIfNeeded();
    for (auto& [element, validity, childNeedsStyleRecalc] : styleInvalidationSnapshot(document))
        CHECK(validity == static_cast<uint8_t>(WebCore::Style::Validity::Valid) && !childNeedsStyleRecalc);
}

// Real user-action state of an element, flipped through the user-action set: that set does not invalidate, so only the
// scope under test does (Element::setHovered/setActive would invalidate by themselves).
struct UserActionState {
    bool hovered { false };
    bool active { false };
};

static void setUserActionState(WebCore::Document& document, WebCore::Element& element, UserActionState state)
{
    document.userActionElements().setHovered(element, state.hovered);
    document.userActionElements().setActive(element, state.active);
}

// Runs one pseudo-class scope (Scope is the Style:: class or the dom class) over a state change from `initial` to `final`
// and snapshots the invalidation at the three moments that tell the halves of the scope apart:
//   [0] right after the scope began (the "before the change" half has run),
//   [1] after the state changed, scope still live (nothing may have happened),
//   [2] right after the scope ended (the "after the change" half has run, in the destructor).
template<typename Scope, typename Begin>
static Vector<StyleInvalidationSnapshot> pseudoClassPhases(WebCore::Document& document, WebCore::Element& element, UserActionState initial, UserActionState final, Begin&& begin)
{
    setUserActionState(document, element, initial);
    expectCleanStyle(document);
    Vector<StyleInvalidationSnapshot> phases;
    {
        std::optional<Scope> scope;
        begin(scope);
        phases.append(styleInvalidationSnapshot(document));
        setUserActionState(document, element, final);
        phases.append(styleInvalidationSnapshot(document));
        scope.reset();
        phases.append(styleInvalidationSnapshot(document));
    }
    setUserActionState(document, element, { });
    return phases;
}

static void setPoolKey(WebCore::Element& key, const WebCore::QualifiedName& name)
{
    key.ensureUniqueElementData().addAttribute(name, AtomString("1"_s));
}

static void clearPoolKey(WebCore::Element& key, const WebCore::QualifiedName& name)
{
    auto& data = key.ensureUniqueElementData();
    auto index = data.findAttributeIndexByName(name);
    if (index != WebCore::ElementData::attributeNotFound)
        data.removeAttributeAt(index);
}

static constexpr size_t poolKeyCount = 8;

// Scopes over pool keys (k<i> gaining data-k invalidates m<i> when its scope ends, and only then: the attribute goes from
// absent to present, so the rule is in the "after" half only) mixed with a pseudo-class scope on `hover`, begun and ended
// in the orders that tell a token-directed pool from a stack:
//   [0..2]  LIFO nesting (two scopes, inner ends first),
//   [3..12] out-of-order ends, with slots freed while other scopes stay live reused by a later attribute scope and by a
//           pseudo-class scope (the pooled variant changes kind),
//   [13..21] all eight keys live at once (the slot vector grows), ended in a scrambled order.
template<typename Attribute, typename Pseudo>
static Vector<StyleInvalidationSnapshot> slotPoolPhases(WebCore::Document& document, WebCore::Element& hover, const std::array<RefPtr<WebCore::Element>, poolKeyCount>& keys, const WebCore::QualifiedName& dataK)
{
    using PseudoClass = WebCore::CSSSelector::PseudoClass;
    Vector<StyleInvalidationSnapshot> phases;
    auto snapshot = [&] { phases.append(styleInvalidationSnapshot(document)); };
    auto begin = [&](std::optional<Attribute>& scope, size_t index) {
        scope.emplace(*keys[index], dataK, nullAtom(), AtomString("1"_s));
        setPoolKey(*keys[index], dataK);
    };
    auto clearAll = [&] {
        for (auto& key : keys)
            clearPoolKey(*key, dataK);
        setUserActionState(document, hover, { });
    };

    // LIFO.
    {
        expectCleanStyle(document);
        std::optional<Attribute> outer, inner;
        begin(outer, 0);
        begin(inner, 1);
        snapshot();
        inner.reset();
        snapshot();
        outer.reset();
        snapshot();
    }
    clearAll();

    // Out of order, with reuse of a freed slot while other scopes stay live.
    {
        expectCleanStyle(document);
        std::optional<Attribute> s0, s1, s2, s3, s4;
        std::optional<Pseudo> hoverScope;
        begin(s0, 0);
        begin(s1, 1);
        begin(s2, 2);
        snapshot();
        s1.reset();                                 // the middle one, with s0 and s2 live
        snapshot();
        begin(s3, 3);                               // reuses s1's slot while s0 and s2 are live
        snapshot();
        s0.reset();                                 // the oldest, with s2 and s3 live
        snapshot();
        hoverScope.emplace(hover, PseudoClass::Hover, true); // reuses s0's slot (attribute -> pseudo-class) with s2, s3 live
        setUserActionState(document, hover, { true, false });
        snapshot();
        s2.reset();                                 // with s3 and the pseudo-class scope live
        snapshot();
        begin(s4, 4);                               // reuses s2's slot while s3 and the pseudo-class scope are live
        snapshot();
        hoverScope.reset();                         // the pseudo-class scope, with s3 and s4 live
        snapshot();
        s3.reset();
        snapshot();
        s4.reset();
        snapshot();
    }
    clearAll();

    // Every key live at once, ended in a scrambled order.
    {
        expectCleanStyle(document);
        std::array<std::optional<Attribute>, poolKeyCount> scopes;
        for (size_t i = 0; i < poolKeyCount; ++i)
            begin(scopes[i], i);
        snapshot();
        for (size_t index : { 5, 0, 7, 2, 6, 1, 4, 3 }) {
            scopes[index].reset();
            snapshot();
        }
    }
    clearAll();
    return phases;
}

static void checkStyleLayer(Margen::Engine& engine)
{
    auto page = engine.createPage("g3-style-layer", 320, 240);
    CHECK(page);
    // Fixture. [data-on] + p / [data-on] ~ div span: attribute rules (a -> p, s). :hover i / :hover + b / :active ~ u: pseudo-class
    // rules with the universal key, so that h's hover/active changes reach its descendant hi, its next sibling hb and the later
    // sibling hu (relations Ancestor, DirectSibling, IndirectSibling). [data-k] + em: one attribute rule that makes each pool key
    // k<i> invalidate exactly its own sibling m<i>, so that eight scopes are independently observable.
    std::string html = "<!doctype html><style>[data-on] + p { color: red } [data-on] ~ div span { color: blue }"
        " :hover i { color: red } :hover + b { color: red } :active ~ u { color: red } [data-k] + em { color: red }</style>"
        "<div id='a'></div><p id='p'>p</p><div><span id='s'>s</span></div>"
        "<div id='h'><i id='hi'>i</i></div><b id='hb'>b</b><u id='hu'>u</u><div id='pool'>";
    for (int i = 0; i < 8; ++i)
        html += "<div id='k" + std::to_string(i) + "'></div><em id='m" + std::to_string(i) + "'>m</em>";
    html += "</div><div id='host'></div>";
    CHECK(page->loadHTML(html, "http://app.test/g3-style"));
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
    CHECK(&styleLayer.documentStyleSheets(*document) == static_cast<WebCore::TreeScopeStyleSheets*>(&WebCore::Style::documentScope(*document)));
    CHECK(&styleLayer.documentStyleSheetSet(*document) == static_cast<WebCore::DocumentStyleSheets*>(&WebCore::Style::documentScope(*document)));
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
    using InvalidationScope = WebCore::Style::InvalidationScope;
    auto expectSame = [&](const StyleInvalidationSnapshot& oldClass, const StyleInvalidationSnapshot& domClass, const WebCore::Element& mustBeInvalidated) {
        CHECK(isInvalidated(oldClass, mustBeInvalidated));
        CHECK(oldClass == domClass);
    };

    RefPtr h = document->getElementById(AtomString("h"_s));
    RefPtr hi = document->getElementById(AtomString("hi"_s));
    RefPtr hb = document->getElementById(AtomString("hb"_s));
    RefPtr hu = document->getElementById(AtomString("hu"_s));
    CHECK(h && hi && hb && hu);
    std::array<RefPtr<WebCore::Element>, poolKeyCount> keys;
    std::array<RefPtr<WebCore::Element>, poolKeyCount> marked;
    for (size_t i = 0; i < poolKeyCount; ++i) {
        keys[i] = document->getElementById(AtomString(WTF::String::fromUTF8(("k" + std::to_string(i)).c_str())));
        marked[i] = document->getElementById(AtomString(WTF::String::fromUTF8(("m" + std::to_string(i)).c_str())));
        CHECK(keys[i] && marked[i]);
    }

    // The elements an invalidation snapshot left invalidated, by fixture name (fixed order), as "m0,m3,hi".
    auto marks = [&](const StyleInvalidationSnapshot& snapshot) {
        std::string result;
        auto add = [&](const char* name, const RefPtr<WebCore::Element>& element) {
            if (!isInvalidated(snapshot, *element))
                return;
            result += result.empty() ? "" : ",";
            result += name;
        };
        for (size_t i = 0; i < poolKeyCount; ++i)
            add(("m" + std::to_string(i)).c_str(), marked[i]);
        add("p", p);
        add("s", s);
        add("hi", hi);
        add("hb", hb);
        add("hu", hu);
        add("host", host);
        return result;
    };
#define CHECK_MARKS(label, snapshot, expected) do { \
        auto actualMarks = marks(snapshot); \
        if (actualMarks != (expected)) { std::fprintf(stderr, "FAIL line %d: %s: invalidated {%s}, expected {%s}\n", __LINE__, label, actualMarks.c_str(), expected); std::exit(1); } \
    } while (false)

    // Shadow-host rule (:host(:hover) span, see above): a change of any of the four forms invalidates the host's
    // subtree in the constructor, whatever the values, and the destructor adds nothing.
    {
        auto checkHost = [&](const char* label, auto&& begin) {
            auto oldPhases = pseudoClassPhases<WebCore::Style::PseudoClassChangeInvalidation>(*document, *host, { }, { true, true }, begin);
            auto domPhases = pseudoClassPhases<WebCore::PseudoClassChangeInvalidation>(*document, *host, { }, { true, true }, begin);
            expectSame(oldPhases[2], domPhases[2], *host);
            CHECK(oldPhases == domPhases);
            CHECK_MARKS(label, domPhases[0], "host");
            CHECK_MARKS(label, domPhases[1], "host");
            CHECK_MARKS(label, domPhases[2], "host");
        };
        checkHost("host value form", [&](auto& scope) { scope.emplace(*host, PseudoClass::Hover, true); });
        checkHost("host any-value form", [&](auto& scope) {
            using T = typename std::decay_t<decltype(scope)>::value_type;
            scope.emplace(*host, PseudoClass::Hover, T::AnyValue);
        });
        checkHost("host value-list form", [&](auto& scope) {
            scope.emplace(*host, std::initializer_list<std::pair<PseudoClass, bool>> { { PseudoClass::Hover, true }, { PseudoClass::Active, true } });
        });
        checkHost("host any-value-list form", [&](auto& scope) {
            using T = typename std::decay_t<decltype(scope)>::value_type;
            scope.emplace(*host, std::initializer_list<PseudoClass> { PseudoClass::Hover, PseudoClass::Active }, T::AnyValue);
        });
    }

    // Ordinary pseudo-class rules (:hover i, :hover + b, :active ~ u) on h, with the pseudo-class really changing inside
    // the scope. The value decides which half of the scope invalidates: a value that is true for a non-negated rule
    // invalidates in the destructor (the rule matches after the change), false in the constructor (it matches before it),
    // any value in both. Each case checks, for the Style:: class and the dom class, the three phases of pseudoClassPhases
    // against each other and against the elements that must be invalidated at each phase.
    {
        auto checkPseudo = [&](const char* label, UserActionState initial, UserActionState final, auto&& begin, const char* atBegin, const char* afterChange, const char* atEnd) {
            auto oldPhases = pseudoClassPhases<WebCore::Style::PseudoClassChangeInvalidation>(*document, *h, initial, final, begin);
            auto domPhases = pseudoClassPhases<WebCore::PseudoClassChangeInvalidation>(*document, *h, initial, final, begin);
            CHECK(oldPhases == domPhases);
            CHECK_MARKS(label, domPhases[0], atBegin);
            CHECK_MARKS(label, domPhases[1], afterChange);
            CHECK_MARKS(label, domPhases[2], atEnd);
        };
        // Value true: the destructor invalidates; a false value, any value and a lying value differ in phase [0].
        checkPseudo("hover true, 0->1", { }, { true, false }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, true); }, "", "", "hi,hb");
        checkPseudo("hover false, 1->0", { true, false }, { }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, false); }, "hi,hb", "hi,hb", "hi,hb");
        checkPseudo("hover true, 1->0 (value contradicts the change)", { true, false }, { }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, true); }, "", "", "");
        checkPseudo("hover false, 0->1 (value contradicts the change)", { }, { true, false }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, false); }, "", "", "");
        checkPseudo("hover any, 1->0", { true, false }, { }, [&](auto& scope) {
            using T = typename std::decay_t<decltype(scope)>::value_type;
            scope.emplace(*h, PseudoClass::Hover, T::AnyValue);
        }, "hi,hb", "hi,hb", "hi,hb");
        checkPseudo("hover any, 0->1", { }, { true, false }, [&](auto& scope) {
            using T = typename std::decay_t<decltype(scope)>::value_type;
            scope.emplace(*h, PseudoClass::Hover, T::AnyValue);
        }, "", "", "hi,hb");
        // Non-default invalidation scopes: All reaches descendants (:hover i) and siblings (:hover + b); SelfChildrenAndSiblings
        // leaves out the universal ancestor rule; Descendants keeps only it.
        checkPseudo("hover true, All", { }, { true, false }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, true, InvalidationScope::All); }, "", "", "hi,hb");
        checkPseudo("hover true, SelfChildrenAndSiblings", { }, { true, false }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, true, InvalidationScope::SelfChildrenAndSiblings); }, "", "", "hb");
        checkPseudo("hover true, Descendants", { }, { true, false }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, true, InvalidationScope::Descendants); }, "", "", "hi");
        checkPseudo("hover false, SelfChildrenAndSiblings", { true, false }, { }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, false, InvalidationScope::SelfChildrenAndSiblings); }, "hb", "hb", "hb");
        checkPseudo("hover false, Descendants", { true, false }, { }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, false, InvalidationScope::Descendants); }, "hi", "hi", "hi");
        // The lists: every entry counts with its own value. Active reaches hu (:active ~ u); Hover alone never does.
        checkPseudo("hover true only, active changes too", { }, { true, true }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Hover, true); }, "", "", "hi,hb");
        checkPseudo("active true only, hover changes too", { }, { true, true }, [&](auto& scope) { scope.emplace(*h, PseudoClass::Active, true); }, "", "", "hu");
        checkPseudo("{hover true, active true}", { }, { true, true }, [&](auto& scope) {
            scope.emplace(*h, std::initializer_list<std::pair<PseudoClass, bool>> { { PseudoClass::Hover, true }, { PseudoClass::Active, true } });
        }, "", "", "hi,hb,hu");
        checkPseudo("{hover true, active false}", { false, true }, { true, false }, [&](auto& scope) {
            scope.emplace(*h, std::initializer_list<std::pair<PseudoClass, bool>> { { PseudoClass::Hover, true }, { PseudoClass::Active, false } });
        }, "hu", "hu", "hi,hb,hu");
        checkPseudo("{hover false, active true}", { true, false }, { false, true }, [&](auto& scope) {
            scope.emplace(*h, std::initializer_list<std::pair<PseudoClass, bool>> { { PseudoClass::Hover, false }, { PseudoClass::Active, true } });
        }, "hi,hb", "hi,hb", "hi,hb,hu");
        checkPseudo("{hover, active} any, 1->0", { true, true }, { }, [&](auto& scope) {
            using T = typename std::decay_t<decltype(scope)>::value_type;
            scope.emplace(*h, std::initializer_list<PseudoClass> { PseudoClass::Hover, PseudoClass::Active }, T::AnyValue);
        }, "hi,hb,hu", "hi,hb,hu", "hi,hb,hu");
        checkPseudo("{active, hover} any, 0->1", { }, { true, true }, [&](auto& scope) {
            using T = typename std::decay_t<decltype(scope)>::value_type;
            scope.emplace(*h, std::initializer_list<PseudoClass> { PseudoClass::Active, PseudoClass::Hover }, T::AnyValue);
        }, "", "", "hi,hb,hu");
    }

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

    // The pool is not a stack: scopes that end out of order, slots freed while other scopes stay live and then reused
    // (by the same and by another kind of scope), and more live scopes than the pool has slots. Every scope's effect is
    // independently observable (its own m<i>, or hi/hb for the pseudo-class scope), and snapshots between the begins and
    // ends show that exactly the ended scope ran its destructor each time: a stack-ordered pool would end another scope's
    // half at the first out-of-order end, and a wrong free-list entry would end a live scope when its slot is reused.
    WebCore::QualifiedName dataK { nullAtom(), AtomString("data-k"_s), nullAtom() };
    auto oldPool = slotPoolPhases<WebCore::Style::AttributeChangeInvalidation, WebCore::Style::PseudoClassChangeInvalidation>(*document, *h, keys, dataK);
    auto domPool = slotPoolPhases<WebCore::AttributeChangeInvalidation, WebCore::PseudoClassChangeInvalidation>(*document, *h, keys, dataK);
    CHECK(oldPool.size() == 22 && domPool.size() == oldPool.size());
    for (size_t i = 0; i < oldPool.size(); ++i)
        CHECK(oldPool[i] == domPool[i]);
    const char* expectedPool[] = {
        // LIFO: the inner scope ends first, then the outer one.
        "", "m1", "m0,m1",
        // Out of order: s0 s1 s2 begin; s1 ends; s3 begins (s1's slot); s0 ends; the pseudo-class scope begins (s0's slot);
        // s2 ends; s4 begins (s2's slot); the pseudo-class scope ends; s3 ends; s4 ends.
        "", "m1", "m1", "m0,m1", "m0,m1", "m0,m1,m2", "m0,m1,m2", "m0,m1,m2,hi,hb", "m0,m1,m2,m3,hi,hb", "m0,m1,m2,m3,m4,hi,hb",
    };
    for (size_t i = 0; i < std::size(expectedPool); ++i)
        CHECK_MARKS("slot pool", domPool[i], expectedPool[i]);
    // All eight live, ended as 5 0 7 2 6 1 4 3: after each end exactly the ended keys' m<i> are invalidated.
    CHECK_MARKS("slot pool, all live", domPool[13], "");
    {
        std::array<bool, poolKeyCount> ended { };
        size_t phase = 14;
        for (size_t index : { 5, 0, 7, 2, 6, 1, 4, 3 }) {
            ended[index] = true;
            std::string expected;
            for (size_t i = 0; i < poolKeyCount; ++i) {
                if (ended[i])
                    expected += (expected.empty() ? "m" : ",m") + std::to_string(i);
            }
            CHECK_MARKS("slot pool, all live", domPool[phase++], expected.c_str());
        }
        CHECK(phase == domPool.size());
    }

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
    CHECK(fontSelector && fontSelector.get() != document->fontSelector());
    fontSelector = nullptr;

    document = nullptr;
    page.reset();
    std::puts("G3 style layer PASS: registry, stylesheet collections, invalidation parity, facts, handles");
}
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


// G3 SV2: SVG renderer creation (the factory's rendererKind() switch), the SVG element -> renderer operations of
// DOMSVGRenderLayer and ElementRendererUpdate::SVG*, and the SVG style reads of DOMSVGStyleLayer. The expectations are the
// renderer types the createElementRenderer() bodies produced before the switch existed (read from the original sources),
// geometry known from the markup, and direct reads of the renderers and styles, which stay the parity oracle. Runs with the
// layer-based SVG engine off and on (a runtime setting, set before the elements are created).
class SV2ResourceClient final : public WebCore::SVGResourceElementClient {
public:
    explicit SV2ResourceClient(WebCore::RenderElement& renderer) : m_renderer(renderer) { }
    void resourceChanged(WebCore::SVGElement&) final { ++changes; }
    const WebCore::RenderElement& renderer() const final { return m_renderer.get(); }
    unsigned changes { 0 };
private:
    CheckedRef<WebCore::RenderElement> m_renderer;
};

static void checkSVGRendererLayer(Margen::Engine& engine, bool lbse)
{
    using Type = WebCore::RenderObject::Type;
    using Kind = WebCore::ElementRendererKind;
    const char* url = lbse ? "http://app.test/svg-renderers-lbse" : "http://app.test/svg-renderers";
    auto page = engine.createPage(lbse ? "svg-renderers-lbse" : "svg-renderers", 320, 240);
    CHECK(page);
    static constexpr const char* markup = R"HTML(<svg id="outer" width="300" height="300">
          <defs id="defs">
            <linearGradient id="lg"><stop id="stop" offset="0" stop-color="rgb(0,128,0)" stop-opacity="0.5"/></linearGradient>
            <radialGradient id="rg"/><pattern id="pat" width="4" height="4"><rect id="patcontent" width="4" height="4"/></pattern><marker id="marker"/><mask id="mask"/><clipPath id="clip"/>
            <filter id="filter"><feFlood id="flood" flood-color="rgb(1,2,3)" flood-opacity="0.5"/><feFlood id="floodcc" flood-color="currentcolor"/></filter>
          </defs>
          <symbol id="symbol"/>
          <g id="g"><rect id="rect" x="10" y="20" width="30" height="40"/></g>
          <g id="ghidden" style="display:none"/>
          <g id="gcontents" style="display:contents"/>
          <svg id="inner" x="5" y="5" width="50" height="50"/>
          <a id="a"><circle id="circle" cx="50" cy="50" r="10"/></a>
          <ellipse id="ellipse" cx="1" cy="1" rx="2" ry="3"/>
          <path id="path" d="M0 0 L10 0 L10 10"/>
          <line id="line" x1="0" y1="0" x2="10" y2="10"/>
          <polygon id="polygon" points="0,0 10,0 10,10"/>
          <image id="image" width="10" height="10"/>
          <switch id="switch"><rect id="switchfirst" width="1" height="1"/><circle id="switchsecond" r="1"/></switch>
          <use id="use" href="#rect"/>
          <foreignObject id="fo" width="10" height="10"/>
          <text id="text" x="10" y="90">T<tspan id="tspan">S</tspan><a id="textlink">L</a><textPath id="textpath" href="#path">P</textPath><tref id="tref" href="#tspan"/><altGlyph id="altglyph">G</altGlyph></text>
          <rect id="norender" width="10" height="10" style="display:none"/>
          <rect id="moved" width="5" height="5" style="transform: translate(5px, 7px)"/>
          <rect id="attrmoved" width="5" height="5" transform="translate(3,4)"/>
          <rect id="propmoved" width="5" height="5" style="translate: 2px 3px"/>
        </svg>)HTML";
    CHECK(page->loadHTML(std::string("<!doctype html>") + (lbse ? "<body></body>" : markup), url));
    page->layout();
    RefPtr<WebCore::Document> document = findDocumentByURL(url);
    CHECK(document);
    if (lbse) {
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
    }
    document->updateLayout();
    CHECK(document->settings().layerBasedSVGEngineEnabled() == lbse);
    auto element = [&](const char* id) -> WebCore::Element& {
        auto result = document->getElementById(WTF::AtomString(WTF::String::fromUTF8(id)));
        if (!result)
            std::fprintf(stderr, "missing element %s\n", id);
        CHECK(result);
        WebCore::Element* raw = result.get();
        return *raw;
    };

    // The factory: each element class's rendererKind() selects the renderer class the old createElementRenderer() produced.
    struct Expectation { const char* id; Kind kind; std::optional<Type> legacy; std::optional<Type> layerBased; };
    static const Expectation expectations[] = {
        { "outer", Kind::SVGSVGElement, Type::LegacySVGRoot, Type::SVGRoot },
        { "inner", Kind::SVGSVGElement, Type::LegacySVGViewportContainer, Type::SVGViewportContainer },
        { "defs", Kind::SVGDefsElement, Type::LegacySVGHiddenContainer, Type::SVGHiddenContainer },
        { "lg", Kind::SVGLinearGradientElement, Type::LegacySVGResourceLinearGradient, Type::SVGResourceLinearGradient },
        { "stop", Kind::SVGStopElement, Type::SVGGradientStop, Type::SVGGradientStop },
        { "rg", Kind::SVGRadialGradientElement, Type::LegacySVGResourceRadialGradient, Type::SVGResourceRadialGradient },
        { "pat", Kind::SVGPatternElement, Type::LegacySVGResourcePattern, Type::SVGResourcePattern },
        { "marker", Kind::SVGMarkerElement, Type::LegacySVGResourceMarker, Type::SVGResourceMarker },
        { "mask", Kind::SVGMaskElement, Type::LegacySVGResourceMasker, Type::SVGResourceMasker },
        { "clip", Kind::SVGClipPathElement, Type::LegacySVGResourceClipper, Type::SVGResourceClipper },
        { "filter", Kind::SVGFilterElement, Type::LegacySVGResourceFilter, Type::SVGResourceFilter },
        { "flood", Kind::SVGFilterPrimitiveStandardAttributes, Type::LegacySVGResourceFilterPrimitive, Type::SVGResourceFilterPrimitive },
        { "symbol", Kind::SVGSymbolElement, Type::LegacySVGHiddenContainer, Type::SVGHiddenContainer },
        { "g", Kind::SVGGElement, Type::LegacySVGTransformableContainer, Type::SVGTransformableContainer },
        { "ghidden", Kind::SVGGElement, Type::LegacySVGHiddenContainer, Type::SVGHiddenContainer },
        { "gcontents", Kind::SVGGElement, std::nullopt, std::nullopt },
        { "a", Kind::SVGAElement, Type::LegacySVGTransformableContainer, Type::SVGTransformableContainer },
        { "rect", Kind::SVGRectElement, Type::LegacySVGRect, Type::SVGRect },
        { "circle", Kind::SVGCircleElement, Type::LegacySVGEllipse, Type::SVGEllipse },
        { "ellipse", Kind::SVGEllipseElement, Type::LegacySVGEllipse, Type::SVGEllipse },
        { "path", Kind::SVGPathElement, Type::LegacySVGPath, Type::SVGPath },
        { "line", Kind::SVGGraphicsElement, Type::LegacySVGPath, Type::SVGPath },
        { "polygon", Kind::SVGGraphicsElement, Type::LegacySVGPath, Type::SVGPath },
        { "image", Kind::SVGImageElement, Type::LegacySVGImage, Type::SVGImage },
        { "switch", Kind::SVGSwitchElement, Type::LegacySVGTransformableContainer, Type::SVGTransformableContainer },
        { "switchfirst", Kind::SVGRectElement, Type::LegacySVGRect, Type::SVGRect },
        { "switchsecond", Kind::SVGCircleElement, std::nullopt, std::nullopt },
        { "use", Kind::SVGUseElement, Type::LegacySVGTransformableContainer, Type::SVGTransformableContainer },
        { "fo", Kind::SVGForeignObjectElement, Type::LegacySVGForeignObject, Type::SVGForeignObject },
        { "text", Kind::SVGTextElement, Type::SVGText, Type::SVGText },
        { "tspan", Kind::SVGTSpanElement, Type::SVGTSpan, Type::SVGTSpan },
        { "textlink", Kind::SVGAElement, Type::SVGInline, Type::SVGInline },
        { "textpath", Kind::SVGTextPathElement, Type::SVGTextPath, Type::SVGTextPath },
        { "tref", Kind::SVGTRefElement, Type::SVGInline, Type::SVGInline },
        { "altglyph", Kind::SVGAltGlyphElement, Type::SVGTSpan, Type::SVGTSpan },
        { "norender", Kind::SVGRectElement, std::nullopt, std::nullopt },
    };
    for (auto& expectation : expectations) {
        auto& current = element(expectation.id);
        auto expected = lbse ? expectation.layerBased : expectation.legacy;
        bool kindMatches = current.rendererKind() == expectation.kind;
        bool rendererMatches = expected ? (current.renderer() && current.renderer()->type() == *expected) : !current.renderer();
        if (!kindMatches || !rendererMatches)
            std::fprintf(stderr, "svg element %s: kind %s, renderer %s (lbse %d)\n", expectation.id, kindMatches ? "ok" : "WRONG", rendererMatches ? "ok" : "WRONG", lbse);
        CHECK(kindMatches);
        CHECK(rendererMatches);
    }
    // RenderTreeUpdater suppresses display:contents before factory dispatch in both engines.
    // Exercise the factory separately to retain coverage of its different legacy/LBSE branches.
    auto contentsStyle = WebCore::Style::ComputedStyle::clone(element("g").renderer()->style());
    contentsStyle.setDisplay(WebCore::Style::DisplayType::Contents);
    WebCore::RenderTreePosition insertionPosition(*element("outer").renderer());
    auto contentsRenderer = WebCore::createRendererForElement(element("gcontents"), WTF::move(contentsStyle), insertionPosition);
    CHECK(!!contentsRenderer == lbse);
    if (contentsRenderer)
        CHECK(contentsRenderer->type() == Type::SVGTransformableContainer);
    // Elements that never had an override keep Element's kind.
    CHECK(element("outer").parentElement()->rendererKind() == WebCore::ElementRendererKind::Generic);

    // The render layer's SVG operations against the geometry of the markup.
    auto& svgRender = WebCore::DOMLayerRegistry::render().svg();
    auto close = [](float a, float b, float epsilon = 0.01f) { return std::abs(a - b) < epsilon; };
    CHECK(svgRender.objectBoundingBox(element("rect")) == WebCore::FloatRect(10, 20, 30, 40));
    CHECK(downcast<WebCore::SVGGraphicsElement>(element("rect")).getBBox() == WebCore::FloatRect(10, 20, 30, 40));
    CHECK(svgRender.pathBoundingBox(element("path")) == WebCore::FloatRect(0, 0, 10, 10));
    CHECK(svgRender.pathBoundingBox(element("norender")).isEmpty());
    CHECK(svgRender.objectBoundingBox(element("norender")).isEmpty());
    CHECK(svgRender.isHiddenContainer(element("ghidden")));
    CHECK(!svgRender.isHiddenContainer(element("rect")));
    CHECK(svgRender.isFilterPrimitive(element("flood")) == !!element("flood").renderer());
    CHECK(!svgRender.isFilterPrimitive(element("rect")));
    auto svgDocumentResult = document->implementation().createDocument(
        WTF::AtomString(WTF::String::fromUTF8("http://www.w3.org/2000/svg")),
        WTF::AtomString(WTF::String::fromUTF8("svg")), nullptr);
    CHECK(!svgDocumentResult.hasException());
    auto svgDocument = svgDocumentResult.releaseReturnValue();
    auto* svgDocumentRoot = dynamicDowncast<WebCore::SVGElement>(svgDocument->documentElement());
    CHECK(svgDocumentRoot && svgDocumentRoot->parentNode() == svgDocument.ptr());
    svgDocument->clearChildNeedsStyleRecalc();
    CHECK(!svgDocument->childNeedsStyleRecalc());
    svgDocumentRoot->setHasValidStyle();
    svgDocumentRoot->clearChildNeedsStyleRecalc();
    CHECK(!svgDocumentRoot->needsStyleRecalc());
    bool styleWasNeeded = svgDocument->needsStyleRecalc();
    bool childStyleWasNeeded = svgDocumentRoot->needsStyleRecalc();
    auto& detachedDriver = WebCore::DOMLayerRegistry::style().updateDriver(svgDocument.get());
    bool treeUpdateWasPending = detachedDriver.hasPendingRenderTreeUpdate();
    bool layoutWasNeeded = detachedDriver.needsLayout();
    WebCore::SVGFilterPrimitiveStandardAttributes::invalidateFilterPrimitiveParent(svgDocumentRoot);
    CHECK(!svgDocument->childNeedsStyleRecalc());
    CHECK(!svgDocumentRoot->childNeedsStyleRecalc());
    CHECK(svgDocument->needsStyleRecalc() == styleWasNeeded);
    CHECK(svgDocumentRoot->needsStyleRecalc() == childStyleWasNeeded);
    CHECK(detachedDriver.hasPendingRenderTreeUpdate() == treeUpdateWasPending);
    CHECK(detachedDriver.needsLayout() == layoutWasNeeded);
    CHECK(!svgRender.layerBasedCTM(element("norender"), nullptr, false));
    CHECK(downcast<WebCore::SVGGraphicsElement>(element("attrmoved")).getCTM() == WebCore::AffineTransform(1, 0, 0, 1, 3, 4));
    auto rectLength = svgRender.shapeTotalLength(element("rect"));
    CHECK(rectLength && close(*rectLength, 140));
    auto pathLength = svgRender.shapeTotalLength(element("path"));
    CHECK(pathLength && close(*pathLength, 20));
    auto circleLength = svgRender.shapeTotalLength(element("circle"));
    CHECK(circleLength && close(*circleLength, 62.8318f, 0.2f));
    CHECK(close(downcast<WebCore::SVGGeometryElement>(element("rect")).getTotalLength(), 140));
    CHECK(!svgRender.shapeTotalLength(element("norender")));
    auto pointAt = svgRender.shapePointAtLength(element("rect"), 15);
    CHECK(pointAt && close(pointAt->x(), 25) && close(pointAt->y(), 20));
    CHECK(!svgRender.shapePointAtLength(element("norender"), 1));
    // A shape that is not displayed has no renderer to ask, and still knows its own geometry (SVG 2, "SVGGeometryElement").
    auto& notDisplayed = downcast<WebCore::SVGGeometryElement>(element("norender"));
    CHECK(close(notDisplayed.getTotalLength(), 40));
    auto pointNotDisplayed = notDisplayed.getPointAtLength(1);
    CHECK(!pointNotDisplayed.hasException());
    CHECK(pointNotDisplayed.returnValue()->x() == 1 && !pointNotDisplayed.returnValue()->y());
    CHECK(svgRender.shapeIsPointInFill(element("rect"), WebCore::FloatPoint(15, 30)) == std::optional<bool>(true));
    CHECK(svgRender.shapeIsPointInFill(element("rect"), WebCore::FloatPoint(100, 100)) == std::optional<bool>(false));
    CHECK(svgRender.shapeIsPointInStroke(element("rect"), WebCore::FloatPoint(100, 100)) == std::optional<bool>(false));
    CHECK(!svgRender.shapeIsPointInFill(element("norender"), WebCore::FloatPoint(1, 1)));
    // Type-guarded operations answer by the renderer's class.
    CHECK(svgRender.invalidateMaskResource(element("mask")) == lbse);
    CHECK(!svgRender.invalidateMaskResource(element("rect")));
    CHECK(svgRender.markFilterEffectForRepaint(element("flood"), nullptr) == !!element("flood").renderer());
    CHECK(!svgRender.markFilterEffectForRepaint(element("rect"), nullptr));
    CHECK(svgRender.imageViewportAttributeChanged(element("rect")) == WebCore::DOMSVGRenderLayer::ImageViewportChange::NotAnImage);
    unsigned imageReads = 0;
    WTF::Function<RefPtr<WebCore::CachedImage>()> imageSupplier = [&]() -> RefPtr<WebCore::CachedImage> { ++imageReads; return nullptr; };
    svgRender.setImageResourceCachedImage(element("rect"), imageSupplier);
    CHECK(imageReads == 0);
    svgRender.setImageResourceCachedImage(element("image"), imageSupplier);
    CHECK(imageReads == 1);
    auto imageChange = svgRender.imageViewportAttributeChanged(element("image"));
    CHECK(imageChange != WebCore::DOMSVGRenderLayer::ImageViewportChange::NotAnImage);
    if (lbse)
        CHECK(imageChange == WebCore::DOMSVGRenderLayer::ImageViewportChange::UpdateRenderer);
    auto rectTransform = svgRender.cssTransformInfo(element("rect"));
    CHECK(rectTransform.hasStyle && !rectTransform.hasSpecifiedTransform && !rectTransform.hasTranslateScaleOrRotate);
    auto noTransform = svgRender.cssTransformInfo(element("norender"));
    CHECK(!noTransform.hasStyle && !noTransform.hasSpecifiedTransform && !noTransform.hasTranslateScaleOrRotate);
    CHECK(downcast<WebCore::SVGGraphicsElement>(element("attrmoved")).animatedLocalTransform() == WebCore::AffineTransform(1, 0, 0, 1, 3, 4));
    if (!lbse) {
        auto moved = svgRender.cssTransformInfo(element("moved"));
        CHECK(moved.hasStyle && moved.hasSpecifiedTransform);
        auto propMoved = svgRender.cssTransformInfo(element("propmoved"));
        CHECK(propMoved.hasStyle && !propMoved.hasSpecifiedTransform && propMoved.hasTranslateScaleOrRotate);
        CHECK(downcast<WebCore::SVGGraphicsElement>(element("moved")).animatedLocalTransform() == WebCore::AffineTransform(1, 0, 0, 1, 5, 7));
        CHECK(downcast<WebCore::SVGGraphicsElement>(element("propmoved")).animatedLocalTransform() == WebCore::AffineTransform(1, 0, 0, 1, 2, 3));
        // ElementRendererUpdate::SVG* values reach the renderer: marking for layout needs a layout; other values fall through.
        auto& rectElement = element("rect");
        CHECK(rectElement.renderer() && !rectElement.renderer()->needsLayout());
        auto& rectRenderer = *rectElement.renderer();
        CHECK(!WebCore::dispatchSVGElementStateDidChange(rectRenderer, WebCore::ElementRendererUpdate::AltTextChanged));
        CHECK(rectElement.rendererHandle());
        rectElement.rendererHandle()->elementStateDidChange(WebCore::ElementRendererUpdate::SVGMarkForLayoutAndParentResourceInvalidation);
        CHECK(rectElement.renderer()->needsLayout());
        document->updateLayout();
        CHECK(!rectElement.renderer()->needsLayout());
    }

    // Every declared SVG notification is handled in both engines, with the right receiver type.
    // Missing cases must fail even when their guarded action is a no-op on this engine.
    using Update = WebCore::ElementRendererUpdate;
    struct Notification { Update update; const char* receiver; };
    const Notification notifications[] = {
        { Update::SVGRepaintClientsOfReferencedResources, "clip" },
        { Update::SVGInvalidateMarker, "marker" },
        { Update::SVGInvalidateFilter, "filter" },
        { Update::SVGInvalidatePattern, "pat" },
        { Update::SVGDirtyVisibleContentStatus, "rect" },
        { Update::SVGInvalidateResourceImageBuffers, "rect" },
        { Update::SVGMarkFilterEffectForRebuild, "flood" },
        { Update::SVGMarkForLayoutAndParentResourceInvalidation, "rect" },
        { Update::SVGTextPositioningValuesChanged, "text" },
        { Update::SVGResourceContainerIdChanged, "pat" },
        { Update::SVGMarkAllClientsForRepaint, "patcontent" },
    };
    for (auto& notification : notifications) {
        CHECK(element(notification.receiver).renderer());
        CHECK(WebCore::dispatchSVGElementStateDidChange(*element(notification.receiver).renderer(), notification.update));
    }
    CHECK(!WebCore::dispatchSVGElementStateDidChange(*element("rect").renderer(), Update::AltTextChanged));
    document->updateLayout();

    if (!lbse) {
        auto& pattern = downcast<WebCore::LegacyRenderSVGResourceContainer>(*element("pat").renderer());
        auto& extension = WebCore::svgTreeScopeExtension(*document);
        auto id = element("pat").getIdAttribute();
        CHECK(extension.lookupLegacySVGResoureById(id) == &pattern);
        extension.removeSVGResource(id, pattern);
        CHECK(!extension.lookupLegacySVGResoureById(id));
        element("pat").rendererHandle()->elementStateDidChange(Update::SVGResourceContainerIdChanged);
        CHECK(extension.lookupLegacySVGResoureById(id) == &pattern);
    }

    if (lbse) {
        // Observe the callback through the real RendererHandle/RenderElement forwarding path.
        // Returning true without invalidating the resource must fail too.
        for (auto [update, id] : { Notification { Update::SVGInvalidateMarker, "marker" },
                                  Notification { Update::SVGInvalidateFilter, "filter" },
                                  Notification { Update::SVGInvalidatePattern, "pat" },
                                  Notification { Update::SVGResourceContainerIdChanged, "pat" } }) {
            auto& resource = downcast<WebCore::SVGElement>(element(id));
            SV2ResourceClient client(*element("rect").renderer());
            resource.addReferencingCSSClient(client);
            CHECK(client.changes == 0);
            resource.rendererHandle()->elementStateDidChange(update);
            CHECK(client.changes == 1);
            resource.removeReferencingCSSClient(client);
        }
    }

    // Attribute mutation must update the rendered transform, not just the DOM's matrix.
    auto& transformedElement = element("attrmoved");
    auto beforeTransformBounds = transformedElement.getBoundingClientRect();
    CHECK(!transformedElement.setAttribute(WTF::AtomString(WTF::String::fromUTF8("transform")),
        WTF::AtomString(WTF::String::fromUTF8("translate(9,11)"))).hasException());
    document->updateLayout();
    auto afterTransformBounds = transformedElement.getBoundingClientRect();
    CHECK(close(afterTransformBounds->x(), beforeTransformBounds->x() + 6));
    CHECK(close(afterTransformBounds->y(), beforeTransformBounds->y() + 7));

    // The style layer's SVG reads against the styles of the renderers.
    auto& svgStyle = WebCore::DOMLayerRegistry::style().svg();
    for (const char* id : { "flood", "floodcc" }) {
        auto* renderer = element(id).renderer();
        if (!renderer) {
            CHECK(lbse);
            continue;
        }
        auto& style = renderer->style();
        CHECK(svgStyle.floodColorContainsCurrentColor(style) == style.floodColor().containsCurrentColor());
        CHECK(svgStyle.floodColorContainsCurrentColor(style) == (id == std::string("floodcc")));
        CHECK(svgStyle.floodOpacity(style) == WebCore::Style::evaluate<float>(style.floodOpacity()));
        CHECK(svgStyle.floodColorResolvingCurrentColor(style) == style.floodColorResolvingCurrentColor());
        CHECK(svgStyle.floodColorResolvingCurrentColorApplyingColorFilter(style) == style.floodColorResolvingCurrentColorApplyingColorFilter());
        CHECK(svgStyle.lightingColorContainsCurrentColor(style) == style.lightingColor().containsCurrentColor());
        CHECK(svgStyle.lightingColorResolvingCurrentColorApplyingColorFilter(style) == style.lightingColorResolvingCurrentColorApplyingColorFilter());
        CHECK(svgStyle.visitedDependentColor(style) == style.visitedDependentColor());
    }
    if (element("flood").renderer())
        CHECK(close(svgStyle.floodOpacity(element("flood").renderer()->style()), 0.5f));
    auto& stop = downcast<WebCore::SVGStopElement>(element("stop"));
    auto& stopStyle = stop.renderer()->style();
    auto stopColor = stopStyle.stopColorResolvingCurrentColor().colorWithAlphaMultipliedBy(WebCore::Style::evaluate<float>(stopStyle.stopOpacity()));
    CHECK(stop.stopColorIncludingOpacity() == stopColor);
    CHECK(svgStyle.stopColorIncludingOpacity(stopStyle) == stopColor);
    CHECK(stop.stopColorIncludingOpacity() != WebCore::Color::black);
    // The system colour resolver of the colour parser is the style layer's.
    CHECK(svgStyle.systemColorFromKeyword(WebCore::CSSValueCanvas, { }) == WebCore::Style::colorFromKeyword(WebCore::CSSValueCanvas, { }));
    std::puts(lbse ? "SV2 plumbing PASS: LBSE on: renderer kinds, factory switch, render and style operations of the SVG layer"
                   : "SV2 plumbing PASS: renderer kinds, factory switch, render and style operations of the SVG layer (legacy engine)");
}


// G3 N2: Node, ContainerNode, text, shadow trees, tree scopes and events reach the render and style layers through the dom
// interfaces (RendererHandle, DOMRenderLayer, DocumentLayoutQueries, EventView, TreeScope extensions). Every expectation is computed
// from the render tree and the frame view directly, which stay the parity oracle.
static void checkNodeLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-node-layer";
    auto page = engine.createPage("g3-node-layer", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><body style="margin:0">
        <div id="box" style="width:100px;height:50px;margin:10px;border:2px solid;padding:3px">text<span id="inner">in</span></div>
        <div id="edit" contenteditable="true">ed</div>
        <div id="nosel" style="-webkit-user-select:none;-webkit-user-drag:element">n</div>
        <div id="none" style="display:none"><i id="ni">x</i></div>
        <span id="combine" style="-webkit-text-combine:horizontal">12</span>
        <div id="host"><b id="slotted" slot="s1">slotted</b></div>
        <svg width="100" height="100"><text id="svgtext" x="5" y="20">svg</text><defs><rect id="r" width="10" height="10"/></defs><use id="u" href="#r"/></svg>)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        // The document owns the element for the rest of the check; return it without the local RefPtr.
        Element* raw = result.get();
        return *raw;
    };

    // Node::m_renderer is a RendererHandle*: renderer() converts it back without the complete type, which is the same address
    // because RenderObject derives from RendererHandle first (rendering/RenderObject.h, RenderObjectHandle).
    auto& box = element("box");
    auto& inner = element("inner");
    RefPtr boxText = box.firstChild();
    CHECK(box.renderer() && inner.renderer() && boxText && boxText->renderer() && renderViewOf(*document));
    for (Node* node : { static_cast<Node*>(&box), static_cast<Node*>(&inner), boxText.get(), static_cast<Node*>(document.get()) }) {
        CHECK(node->rendererHandle() == static_cast<RendererHandle*>(node->renderer()));
        CHECK(static_cast<void*>(node->rendererHandle()) == static_cast<void*>(node->renderer()));
    }
    CHECK(box.renderStyle() == &box.renderer()->style());
    CHECK(&box.rendererHandle()->computedStyle() == &box.renderer()->style());
    CHECK(!element("none").renderer() && !element("none").rendererHandle() && !element("none").renderStyle());

    // Editability and selection start read the style facts.
    CHECK(element("edit").isContentEditable() && element("edit").isContentRichlyEditable());
    CHECK(!box.isContentEditable());
    CHECK(element("edit").computeEditability(Node::UserSelectAllTreatment::NotEditable, Node::ShouldUpdateStyle::DoNotUpdate) == Node::Editability::CanEditRichly);
    CHECK(box.computeEditability(Node::UserSelectAllTreatment::NotEditable, Node::ShouldUpdateStyle::DoNotUpdate) == Node::Editability::ReadOnly);
    CHECK(box.canStartSelection() && element("edit").canStartSelection());
    {
        auto& nosel = element("nosel");
        CHECK(nosel.renderer());
        const auto& style = nosel.renderer()->style();
        bool expected = !(style.userDrag() == UserDrag::Element && style.usedUserSelect() == UserSelect::None);
        CHECK(nosel.canStartSelection() == expected);
        CHECK(!expected);
    }

    // Node::absoluteBoundingRect, convertToPage and convertFromPage.
    {
        bool isReplaced = true;
        auto rect = box.absoluteBoundingRect(&isReplaced);
        CHECK(!isReplaced);
        CHECK(rect == LayoutRect(box.renderer()->absoluteBoundingBoxRect()));
        CHECK(rect.width() > 0 && rect.height() > 0);
        isReplaced = true;
        CHECK(inner.absoluteBoundingRect(&isReplaced) == rect);
        CHECK(!isReplaced);
        isReplaced = true;
        CHECK(element("none").absoluteBoundingRect(&isReplaced) == LayoutRect { });
        CHECK(!isReplaced);
        FloatPoint p(3, 4);
        CHECK(inner.convertToPage(p) == inner.renderer()->localToAbsolute(p, MapCoordinatesMode::UseTransforms));
        CHECK(inner.convertFromPage(p) == inner.renderer()->absoluteToLocal(p, MapCoordinatesMode::UseTransforms));
        CHECK(element("ni").convertToPage(p) == element("none").convertToPage(p));
        CHECK(element("ni").convertFromPage(p) == element("none").convertFromPage(p));
    }

    // Text renderers are created by the render layer's factory for the text kinds.
    {
        auto textRenderer = [&](const char* id) { RefPtr text = element(id).firstChild(); CHECK(text && text->renderer()); return text->renderer(); };
        CHECK(!is<RenderSVGInlineText>(boxText->renderer()) && !is<RenderCombineText>(boxText->renderer()));
        CHECK(is<RenderSVGInlineText>(*textRenderer("svgtext")));
        CHECK(is<RenderCombineText>(*textRenderer("combine")));
    }

    // Style scopes: Style::Scope::forNode(node) is node.treeScope().styleSheets().
    CHECK(&document->treeScope().styleSheets() == static_cast<TreeScopeStyleSheets*>(&WebCore::Style::documentScope(*document)));
    CHECK(&box.treeScope().styleSheets() == &document->treeScope().styleSheets());
    CHECK(&Style::Scope::forNode(box) == &WebCore::Style::documentScope(*document));

    // The SVG resources of a tree scope are its SVG extension, created by the SVG namespace provider on first use.
    {
        auto& use = downcast<SVGElement>(element("u"));
        auto& extension = svgTreeScopeExtension(document->treeScope());
        CHECK(&svgTreeScopeExtension(*document) == &extension);
        CHECK(document->extension(TreeScopeExtensionSlot::SVG) == &extension);
        auto id = AtomString("g3-n2-pending"_s);
        CHECK(!extension.isIdOfPendingSVGResource(id));
        extension.addPendingSVGResource(id, use);
        CHECK(extension.isIdOfPendingSVGResource(id) && extension.isPendingSVGResource(use, id) && use.hasPendingResources());
        auto pending = extension.removePendingSVGResource(id);
        CHECK(pending.contains(use));
        extension.clearHasPendingSVGResourcesIfPossible(use);
        CHECK(!use.hasPendingResources() && !extension.isIdOfPendingSVGResource(id));
    }

    // Hit testing and ranges go through DocumentLayoutQueries.
    {
        auto rect = box.boundingClientRect();
        auto point = FloatPoint(rect.x() + 1, rect.y() + 1);
        CHECK(document->elementFromPoint(point.x(), point.y()) == &box);
        auto elements = document->elementsFromPoint(point.x(), point.y());
        CHECK(!elements.isEmpty() && elements.first().ptr() == &box && elements.last().ptr() == document->documentElement());
        CHECK(!document->elementFromPoint(-5000, -5000));
        auto range = WebCore::Range::create(*document);
        CHECK(!range->selectNodeContents(box).hasException());
        auto rects = range->getClientRects();
        CHECK(rects->length() > 0);
        auto bounding = range->getBoundingClientRect();
        CHECK(bounding->width() > 0 && bounding->height() > 0);
        CHECK(WebCore::Range::boundingClientRect(makeSimpleRange(range)).get().toFloatRect() == bounding->toFloatRect());
    }

    // Mouse events: the event's frame-view conversions are the window's (EventView), the target-relative part is the render layer's.
    {
        auto& eventView = document->windowServices()->eventView();
        auto* view = document->frameView();
        CHECK(view && eventView.hasEventFrameView());
        DoublePoint p(12.5, 7.25);
        CHECK(eventView.windowToDocumentPoint(p) == view->host().absoluteToDocumentPoint(view->windowToContents(p)));
        CHECK(eventView.documentToClientPoint(p) == view->host().documentToClientPoint(p));
        CHECK(eventView.documentToClientOffset() == DoubleSize(view->documentToClientOffset()));
        CHECK(eventView.documentToAbsoluteScaleFactor() == view->host().documentToAbsoluteScaleFactor());
        CHECK(eventView.contentsToRootView(p) == view->contentsToRootView(p));

        auto rect = box.boundingClientRect();
        MouseEventInit init;
        init.clientX = rect.x() + 12;
        init.clientY = rect.y() + 9;
        Ref event = MouseEvent::create(eventNames().clickEvent, init);
        event->setTarget(RefPtr<EventTarget> { &box });
        auto absolute = event->absoluteLocation();
        auto local = box.renderer()->absoluteToLocal(absolute, MapCoordinatesMode::UseTransforms);
        auto* boxModel = box.renderBoxModelObject();
        CHECK(boxModel);
        CHECK(event->offsetX() == std::round(local.x() - boxModel->borderLeft()));
        CHECK(event->offsetY() == std::round(local.y() - boxModel->borderTop()));
        auto* layer = box.renderer()->enclosingLayer();
        while (layer && !layer->isSelfPaintingLayer())
            layer = layer->parent();
        CHECK(layer);
        auto layerPosition = layer->renderer().localToAbsolute(FloatPoint(), MapCoordinatesMode::UseTransforms);
        auto layerInAbsoluteCoords = absolute;
        layerInAbsoluteCoords.moveBy(-layerPosition);
        auto layerLocation = LayoutPoint(layerInAbsoluteCoords.scaled(1 / view->host().documentToAbsoluteScaleFactor()));
        CHECK(event->layerX() == layerLocation.x().toInt() && event->layerY() == layerLocation.y().toInt());
    }

    // Mutation tears the renderers down through DOMRenderLayer: a removed text node, a removed subtree, a slot change.
    {
        auto& host = element("host");
        auto& slotted = element("slotted");
        ShadowRootInit shadowRootInit { };
        shadowRootInit.mode = ShadowRootMode::Open;
        auto shadowRoot = host.attachShadow(shadowRootInit);
        CHECK(!shadowRoot.hasException());
        Ref<ShadowRoot> root = shadowRoot.releaseReturnValue();
        CHECK(!root->setInnerHTML(String::fromUTF8("<slot name='s1'></slot><slot name='s2'></slot>")).hasException());
        page->layout();
        CHECK(slotted.renderer());
        slotted.setAttribute(HTMLNames::slotAttr, "s2"_s);
        CHECK(!slotted.renderer());
        page->layout();
        CHECK(slotted.renderer());

        CHECK(!box.removeChild(*boxText).hasException());
        CHECK(!boxText->renderer());
        CHECK(box.renderer() && inner.renderer());
        Ref protectedBox { box };
        Ref protectedInner { inner };
        RefPtr body = document->body();
        CHECK(body && !body->removeChild(box).hasException());
        CHECK(!box.renderer() && !inner.renderer());
    }
    std::puts("N2 plumbing PASS: renderer handle layout, facts, layout queries, tree-scope extension, event coordinates, teardown");
}

// G3 D3: stylesheet owners reach the collections through TreeScopeStyleSheets, the markup layer answers the link and the
// processing instruction, StyledElement and ColorInputType call the layers, and selector matching (dom/selectors) gives
// the same answers to querySelectorAll, matches and the style resolver (which share SelectorChecker and its caches).
static std::string d3Url(const char* kind, unsigned n)
{
    return std::string("http://app.test/g3-d3-") + kind + "-" + std::to_string(n);
}

static bool d3StyleSelectorMatches(WebCore::Document& document, const WTF::String& selector)
{
    // Every element: the opacity the stylesheet rule gives (.5) is on exactly the elements that querySelectorAll finds.
    auto found = document.querySelectorAll(selector);
    CHECK(!found.hasException());
    Ref list = found.releaseReturnValue();
    WTF::HashSet<WebCore::Element*> queried;
    for (unsigned i = 0; i < list->length(); ++i)
        queried.add(downcast<WebCore::Element>(list->item(i)));
    document.updateStyleIfNeeded();
    bool any = false;
    for (RefPtr element = WebCore::ElementTraversal::firstWithin(document); element; element = WebCore::ElementTraversal::next(*element)) {
        auto opacity = WebCore::CSSComputedStyleDeclaration::create(*element, WebCore::CSSComputedStyleDeclaration::AllowVisited::No)->getPropertyValue(WebCore::CSSPropertyOpacity);
        bool styled = opacity == "0.5"_s;
        bool isQueried = queried.contains(element.get());
        if (styled != isQueried) {
            std::fprintf(stderr, "FAIL selector %s on <%s id=%s>: style %d, querySelectorAll %d\n", selector.utf8().data(), element->localName().string().utf8().data(), element->getIdAttribute().string().utf8().data(), styled, isQueried);
            std::exit(1);
        }
        // matches() has no caches: the same answer as the cached querySelectorAll.
        auto matches = element->matches(selector);
        CHECK(!matches.hasException());
        CHECK(matches.returnValue() == isQueried);
        any |= isQueried;
    }
    return any;
}

static void checkD3Layers(Margen::Engine& engine)
{
    using namespace WebCore;
    unsigned counter = 0;
    auto openDoc = [&](const std::string& html, const char* kind) {
        auto url = d3Url(kind, ++counter);
        auto page = engine.createPage(url.c_str(), 320, 240);
        CHECK(page);
        CHECK(page->loadHTML(html, url.c_str()));
        page->layout();
        RefPtr<Document> document = findDocumentByURL(url.c_str());
        CHECK(document);
        return std::pair { WTF::move(page), document };
    };
    auto& styleLayer = DOMLayerRegistry::style();

    // 1. Stylesheet owners: a <style> in a document registers with the document's collection, one in a shadow root with the
    // shadow root's own (a broken switch to the document scope would list it in document.styleSheets).
    {
        auto [page, document] = openDoc("<!doctype html><style>p { color: red }</style><div id='host'></div><p id='p'>p</p>", "owners");
        CHECK(document->styleSheets().length() == 1);
        RefPtr host = document->getElementById(AtomString("host"_s));
        CHECK(host);
        WebCore::ShadowRootInit shadowRootInit { };
        shadowRootInit.mode = WebCore::ShadowRootMode::Open;
        auto attached = host->attachShadow(shadowRootInit);
        CHECK(!attached.hasException());
        RefPtr<ShadowRoot> root = attached.releaseReturnValue();
        RefPtr<Element> shadowStyle = document->createElement(HTMLNames::styleTag, false);
        shadowStyle->setTextContent("span { color: green }"_s);
        CHECK(!root->appendChild(*shadowStyle).hasException());
        CHECK(root->styleSheets().length() == 1);
        CHECK(document->styleSheets().length() == 1);
        CHECK(downcast<HTMLStyleElement>(*shadowStyle).sheet());
        CHECK(root->treeScope().styleSheets().handle()->get() == &root->styleSheetCollection());
        CHECK(&root->styleSheetCollection() != &styleLayer.documentStyleSheets(*document));

        // The weak handle follows the collection: it is cleared with the shadow root, and a style element that outlives the
        // shadow root can still be edited (a dangling collection pointer would be used here).
        Ref handle = root->styleSheetCollection().handle();
        CHECK(handle->get());
        CHECK(!document->body()->removeChild(*host).hasException());
        host = nullptr;
        root = nullptr;
        CHECK(!handle->get());
        shadowStyle->setTextContent("b { color: blue }"_s);
        shadowStyle = nullptr;
    }

    // Link and PI callers must register in the right collection, balance pending loads,
    // and retain media/disabled behavior. The provider observes PI pending state during loading.
    {
        struct SheetsProbe { Document* document { nullptr }; ProcessingInstruction* instruction { nullptr }; unsigned pendingLoads { 0 }; } probe;
        Margen::ResourceProvider provider;
        provider.userData = &probe;
        provider.resolve = [](void* data, const char*, Margen::ResourceKind kind, Margen::ResourceResult* result) {
            if (kind != Margen::ResourceKind::Stylesheet)
                return false;
            auto& probe = *static_cast<SheetsProbe*>(data);
            if (probe.instruction) {
                CHECK(Style::documentScope(*probe.document).hasPendingSheet(*probe.instruction));
                ++probe.pendingLoads;
            }
            static constexpr char css[] = "span { opacity: .25 }";
            result->data = reinterpret_cast<const uint8_t*>(css);
            result->size = sizeof(css) - 1;
            result->mimeType = "text/css";
            return true;
        };
        engine.setResourceProvider(provider);
        auto [page, document] = openDoc("<!doctype html><div id='host'></div><span id='outside'>outside</span>", "link");
        RefPtr host = document->getElementById(AtomString("host"_s));
        ShadowRootInit init { };
        init.mode = ShadowRootMode::Open;
        auto attached = host->attachShadow(init);
        CHECK(!attached.hasException());
        Ref root = attached.releaseReturnValue();
        Ref span = document->createElement(HTMLNames::spanTag, false);
        span->setTextContent("inside"_s);
        CHECK(!root->appendChild(span).hasException());
        Ref link = downcast<HTMLLinkElement>(document->createElement(HTMLNames::linkTag, false));
        link->setAttributeWithoutSynchronization(HTMLNames::relAttr, AtomString("stylesheet"_s));
        link->setAttributeWithoutSynchronization(HTMLNames::hrefAttr, AtomString("link.css"_s));
        link->setAttributeWithoutSynchronization(HTMLNames::mediaAttr, AtomString("print"_s));
        CHECK(!root->appendChild(link).hasException());
        page->layout();
        CHECK(link->sheet());
        CHECK(root->styleSheets().length() == 1);
        CHECK(!document->styleSheets().length());
        CHECK(span->renderStyle()->opacity() == 1);
        link->setAttribute(HTMLNames::mediaAttr, AtomString("screen"_s));
        page->layout();
        CHECK(span->renderStyle()->opacity() == .25f);
        link->setAttribute(HTMLNames::disabledAttr, emptyAtom());
        page->layout();
        CHECK(span->renderStyle()->opacity() == 1);
        link->removeAttribute(HTMLNames::disabledAttr);
        page->layout();
        CHECK(span->renderStyle()->opacity() == .25f);
        CHECK(document->getElementById(AtomString("outside"_s))->renderStyle()->opacity() == 1);

        auto url = d3Url("pi", ++counter);
        auto xmlPage = engine.createPage(url.c_str(), 320, 240);
        CHECK(xmlPage->loadHTML("<html xmlns='http://www.w3.org/1999/xhtml'><head/><body><span id='pi-target'>pi</span></body></html>", url.c_str(), "application/xhtml+xml"));
        RefPtr xml = findDocumentByURL(url.c_str());
        CHECK(xml);
        auto made = xml->createProcessingInstruction("xml-stylesheet"_s, "type=\"text/css\" href=\"pi.css\" media=\"print\""_s);
        CHECK(!made.hasException());
        Ref instruction = made.releaseReturnValue();
        probe.document = xml.get();
        probe.instruction = instruction.ptr();
        CHECK(!xml->insertBefore(instruction, xml->documentElement()).hasException());
        xmlPage->layout();
        CHECK(probe.pendingLoads == 1);
        CHECK(instruction->sheet());
        CHECK(xml->styleSheets().length() == 1);
        CHECK(!Style::documentScope(*xml).hasPendingSheets());
        RefPtr target = xml->getElementById(AtomString("pi-target"_s));
        CHECK(target && target->renderStyle()->opacity() == 1);
        Margen::MediaFeatures media;
        media.mediaType = Margen::MediaFeatures::MediaType::Print;
        xmlPage->setMediaFeatures(media);
        xmlPage->layout();
        CHECK(target->renderStyle()->opacity() == .25f);
        downcast<CSSStyleSheet>(*instruction->sheet()).setDisabled(true);
        xmlPage->layout();
        CHECK(target->renderStyle()->opacity() == 1);
        CHECK(!xml->removeChild(instruction).hasException());
        CHECK(!xml->styleSheets().length());
        CHECK(!Style::documentScope(*xml).hasPendingSheets());
        engine.setResourceProvider({ });
    }

    // 2. The style attribute: the selectors that target it, through the scope (the oracle is the resolver the element used to ask).
    {
        struct Config { const char* css; Style::SelectorsForStyleAttribute expected; bool siblingInvalidated; };
        Config configs[] = {
            { "p { color: red }", Style::SelectorsForStyleAttribute::None, false },
            { "[style] { color: red }", Style::SelectorsForStyleAttribute::SubjectPositionOnly, false },
            { "[style] ~ div { color: red }", Style::SelectorsForStyleAttribute::NonSubjectPosition, true },
        };
        for (auto& config : configs) {
            auto [page, document] = openDoc(std::string("<!doctype html><style>") + config.css + "</style><div id='a'></div><div id='b'></div>", "styleattr");
            RefPtr a = document->getElementById(AtomString("a"_s));
            RefPtr b = document->getElementById(AtomString("b"_s));
            CHECK(a && b);
            CHECK(styleLayer.documentStyleSheets(*document).selectorsForStyleAttribute() == config.expected);
            CHECK(a->styleResolver().ruleSets().selectorsForStyleAttribute() == config.expected);
            auto snapshot = invalidationAfter(*document, [&] {
                downcast<StyledElement>(*a).setInlineStyleProperty(CSSPropertyColor, "blue"_s);
            });
            CHECK(isInvalidated(snapshot, *a));
            CHECK(a->styleValidity() == (config.expected == Style::SelectorsForStyleAttribute::None ? Style::Validity::InlineStyleInvalid : Style::Validity::ElementInvalid));
            CHECK(isInvalidated(snapshot, *b) == config.siblingInvalidated);
        }
    }

    // 3. Extension style sheets tell the document's collection (DocumentStyleSheets::didChangeExtensionStyleSheets).
    {
        auto [page, document] = openDoc("<!doctype html><p>p</p>", "extension");
        document->updateStyleIfNeeded();
        CHECK(!Style::documentScope(*document).hasPendingUpdate());
        auto contents = StyleSheetContents::create(String(), makeCSSParserContext(*document, URL()));
        contents->parseString("p { color: blue }"_s);
        document->extensionStyleSheets().addAuthorStyleSheetForTesting(WTF::move(contents));
        CHECK(Style::documentScope(*document).hasPendingUpdate());
    }

    // 4. The markup layer: the pseudo-attributes of an xml-stylesheet instruction, and the parser's stack of open elements.
    {
        auto [page, document] = openDoc("<!doctype html><div id='a'></div>", "markup");
        RefPtr a = document->getElementById(AtomString("a"_s));
        CHECK(a);
        auto data = "href=\"style.css\" type=\"text/css\" alternate=\"yes\""_s;
        auto viaLayer = DOMLayerRegistry::markup().parseProcessingInstructionAttributes(protect(document->resourceRequester()), data);
        auto direct = parseAttributes(protect(document->resourceRequester()), data);
        CHECK(viaLayer && direct && *viaLayer == *direct);
        CHECK(viaLayer->get("href"_s) == "style.css"_s);
        CHECK(viaLayer->get("alternate"_s) == "yes"_s);
        auto malformed = "href=\"unterminated"_s;
        CHECK(!parseAttributes(protect(document->resourceRequester()), malformed));
        CHECK(!DOMLayerRegistry::markup().parseProcessingInstructionAttributes(protect(document->resourceRequester()), malformed));
        RefPtr parser = document->htmlDocumentParser();
        CHECK(DOMLayerRegistry::markup().isOnStackOfOpenElements(*document, *a) == (parser && parser->isOnStackOfOpenElements(*a)));

        // Exercise both answers while parsing is active; a missing switch that always
        // returns false would otherwise agree with the completed-document oracle above.
        document->implicitOpen();
        parser = document->htmlDocumentParser();
        CHECK(parser);
        static_cast<DocumentParser&>(*parser).insert(SegmentedString(String("<!doctype html><div id='open-element'>"_s)));
        RefPtr openElement = document->getElementById(AtomString("open-element"_s));
        CHECK(openElement);
        CHECK(parser->isOnStackOfOpenElements(*openElement));
        CHECK(DOMLayerRegistry::markup().isOnStackOfOpenElements(*document, *openElement));
        static_cast<DocumentParser&>(*parser).insert(SegmentedString(String("</div>"_s)));
        CHECK(!parser->isOnStackOfOpenElements(*openElement));
        CHECK(!DOMLayerRegistry::markup().isOnStackOfOpenElements(*document, *openElement));
        document->explicitClose();
    }

    // 5. ColorInputType: the swatch gets the colour through the form-control theme, geometry through the layout queries.
    {
        auto [page, document] = openDoc("<!doctype html><input id='c' type='color' value='#ff0000'>", "color");
        RefPtr input = dynamicDowncast<HTMLInputElement>(document->getElementById(AtomString("c"_s)));
        CHECK(input);
        auto swatchBackground = [&]() {
            RefPtr shadow = input->userAgentShadowRoot();
            CHECK(shadow && shadow->firstChild() && shadow->firstChild()->firstChild());
            RefPtr swatch = dynamicDowncast<HTMLElement>(shadow->firstChild()->firstChild());
            CHECK(swatch && swatch->inlineStyle());
            return swatch->inlineStyle()->getPropertyValue(CSSPropertyBackgroundColor);
        };
        auto expectedBackground = [&](const Color& color) {
            Ref probe = document->createElement(HTMLNames::divTag, false);
            DOMLayerRegistry::render().formControlTheme().setColorWellSwatchBackground(downcast<HTMLElement>(probe.get()), color);
            return downcast<HTMLElement>(probe.get()).inlineStyle() ? downcast<HTMLElement>(probe.get()).inlineStyle()->getPropertyValue(CSSPropertyBackgroundColor) : String();
        };
        auto red = swatchBackground();
        CHECK(!red.isEmpty());
        CHECK(red == expectedBackground(Color::red));
        input->setValue("#00ff00"_s);
        auto green = swatchBackground();
        CHECK(green == expectedBackground(Color(SRGBA<uint8_t> { 0, 255, 0 })));
        CHECK(green != red);

        auto& queries = DOMLayerRegistry::render().layoutQueries(*document);
        CHECK(input->renderer());
        auto expectedRect = protect(document->frameView())->contentsToRootView(input->renderer()->absoluteBoundingBoxRect());
        CHECK(queries.boundingBoxInRootViewCoordinates(*input) == expectedRect);
        CHECK(expectedRect.width() > 0);
#if MARGEN_INTERACTION
        struct ColorProbe { unsigned opens { 0 }; unsigned repaints { 0 }; uint32_t picker { 0 }; IntRect rect; } probe;
        Margen::HostClient host;
        host.userData = &probe;
        host.onPicker = [](void* data, const Margen::PickerRequest* request) {
            auto& probe = *static_cast<ColorProbe*>(data);
            CHECK(request->kind == Margen::PickerKind::Color);
            ++probe.opens;
            probe.picker = request->id;
            probe.rect = IntRect(request->x, request->y, request->width, request->height);
        };
        host.onInvalidate = [](void* data, Margen::PageId, int, int, int width, int height) {
            if (width > 0 && height > 0)
                ++static_cast<ColorProbe*>(data)->repaints;
        };
        engine.setHostClient(host);
        auto activate = [&] {
            auto event = Event::create(eventNames().DOMActivateEvent, Event::CanBubble::Yes, Event::IsCancelable::Yes);
            UserGestureIndicator gesture(IsProcessingUserGesture::Yes, document.get());
            input->inputType()->handleDOMActivateEvent(event);
            return event->defaultHandled();
        };
        CHECK(activate());
        page->layout();
        CHECK(probe.opens == 1 && probe.picker);
        CHECK(probe.rect == expectedRect);
        // Paint first to clear initial layout dirt, then cancel without changing the value:
        // the only repaint must come from ColorInputType::didEndChooser's renderer handle.
        Margen::Bitmap bitmap;
        CHECK(page->paint(bitmap));
        probe.repaints = 0;
        CHECK(page->cancelPicker(probe.picker));
        CHECK(probe.repaints > 0);
        input->setAttribute(HTMLNames::styleAttr, AtomString("display:none"_s));
        page->layout();
        CHECK(!input->renderer());
        CHECK(!activate());
        CHECK(probe.opens == 1);
        engine.setHostClient({ });
#endif
    }

    // 6. The scope-ordinal lookups of dom/selectors.
    {
        auto [page, document] = openDoc("<!doctype html><div id='host'><span id='lc'></span></div>", "ordinal");
        RefPtr host = document->getElementById(AtomString("host"_s));
        RefPtr lightChild = document->getElementById(AtomString("lc"_s));
        CHECK(host && lightChild);
        WebCore::ShadowRootInit shadowRootInit { };
        shadowRootInit.mode = WebCore::ShadowRootMode::Open;
        auto attached = host->attachShadow(shadowRootInit);
        CHECK(!attached.hasException());
        Ref<ShadowRoot> root = attached.releaseReturnValue();
        Ref slot = document->createElement(HTMLNames::slotTag, false);
        CHECK(!root->appendChild(slot.get()).hasException());
        document->updateStyleIfNeeded();
        CHECK(lightChild->assignedSlot() == slot.ptr());
        CHECK(assignedSlotForScopeOrdinal(*lightChild, ScopeOrdinal::FirstSlot) == slot.ptr());
        CHECK(hostForScopeOrdinal(slot.get(), ScopeOrdinal::ContainingHost) == host.get());
        CHECK(!hostForScopeOrdinal(*lightChild, ScopeOrdinal::ContainingHost));
    }

    // 7. Selector matching: querySelectorAll, matches and the style resolver agree for every selector, with its relations
    // committed (positional selectors), :has() caches and the ancestor filter in use.
    {
        static constexpr auto body = "<div id='x' class='a b' data-k='v'><span class='a'>1</span><i>2</i><b>3</b><i>4</i></div>"
            "<div class='a'><span>5</span></div><p></p><ul><li>1</li><li class='a'>2</li><li>3</li></ul>"
            "<div id='y' data-k><input type='checkbox' checked><input disabled><span></span></div><div><b></b><i></i></div>";
        static const char* selectors[] = {
            "div", ".a", "#x", "[data-k]", "[data-k=v]", "div > span", "div span", "b + i", "b ~ i", ":first-child", ":last-child",
            ":nth-child(2)", ":nth-last-child(2n+1)", ":nth-child(odd of .a)", ":not(.a)", ":is(.a, #x) span", ":empty", ":only-child",
            "div:has(> i)", "div:has(+ div)", ":has(~ i)", "div:has(span.a)", "li:nth-of-type(2)", "input:checked", "input:disabled",
            "input:enabled", "div:not(:has(span))", ":is(div, ul):has(.a) > :first-child",
        };
        unsigned matchingSelectors = 0;
        for (auto* selector : selectors) {
            auto [page, document] = openDoc(std::string("<!doctype html><style>") + selector + " { opacity: .5 }</style><body>" + body + "</body>", "selector");
            if (d3StyleSelectorMatches(*document, String::fromUTF8(selector)))
                ++matchingSelectors;
        }
        // A selector that matches nothing still proves parity, but the fixture must exercise most of them.
        CHECK(matchingSelectors + 3 >= std::size(selectors));
    }

    // 8. :has() invalidation after mutation (the relation algebra the style layer shares with the checker): the style of every
    // element follows the selectors through insertions and removals.
    {
        const char* list = "div:has(+ i), div:has(~ u), div:has(> b), div:has(span em)";
        auto [page, document] = openDoc(std::string("<!doctype html><style>") + list + " { opacity: .5 }</style><div id='q1'></div><div id='q2'><span id='sp'></span></div><div id='q3'></div><u id='u'></u>", "has");
        RefPtr q1 = document->getElementById(AtomString("q1"_s));
        RefPtr q2 = document->getElementById(AtomString("q2"_s));
        RefPtr q3 = document->getElementById(AtomString("q3"_s));
        RefPtr sp = document->getElementById(AtomString("sp"_s));
        CHECK(q1 && q2 && q3 && sp);
        auto selector = String::fromUTF8(list);
        CHECK(d3StyleSelectorMatches(*document, selector));
        Ref sibling = document->createElement(HTMLNames::iTag, false);
        Ref child = document->createElement(HTMLNames::bTag, false);
        Ref nested = document->createElement(HTMLNames::emTag, false);
        CHECK(!q1->parentNode()->insertBefore(sibling.get(), q1->nextSibling()).hasException());
        document->updateStyleIfNeeded();
        CHECK(d3StyleSelectorMatches(*document, selector));
        CHECK(!q3->appendChild(child.get()).hasException());
        CHECK(!sp->appendChild(nested.get()).hasException());
        document->updateStyleIfNeeded();
        CHECK(d3StyleSelectorMatches(*document, selector));
        CHECK(!q3->removeChild(child.get()).hasException());
        CHECK(!q1->parentNode()->removeChild(sibling.get()).hasException());
        document->updateStyleIfNeeded();
        CHECK(d3StyleSelectorMatches(*document, selector));
    }
    std::puts("D3 plumbing PASS: stylesheet owners, weak scope handle, style attribute, extension sheets, markup layer, ColorInputType, selector matching");
}

// G3 D2: exercise the migrated callers as well as their concrete geometry oracle. A missing registry
// switch returns zeros/no observations and fails these checks, even when the direct renderer still works.
class D2IntersectionCallback final : public WebCore::IntersectionObserverCallback {
public:
    static Ref<D2IntersectionCallback> create(WebCore::Document& document) { return adoptRef(*new D2IntersectionCallback(document)); }
    bool hasCallback() const final { return true; }
    WebCore::CallbackResult<void> invoke(WebCore::IntersectionObserver&, const Vector<Ref<WebCore::IntersectionObserverEntry>>&, WebCore::IntersectionObserver&) final { return { }; }
    WebCore::CallbackResult<void> invokeRethrowingException(WebCore::IntersectionObserver& observer, const Vector<Ref<WebCore::IntersectionObserverEntry>>& entries, WebCore::IntersectionObserver& other) final { return invoke(observer, entries, other); }
private:
    explicit D2IntersectionCallback(WebCore::Document& document) : IntersectionObserverCallback(&document) { }
};

static void checkDOMServices(Margen::Engine& engine)
{
    using namespace WebCore;
    auto page = engine.createPage("g3-dom-services", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style>
      @view-transition { navigation:auto; }
      ::view-transition, ::view-transition-group(*), ::view-transition-image-pair(*),
      ::view-transition-old(*), ::view-transition-new(*) { animation:none !important; }
      body { margin:0 }
      #box { position:absolute; left:10px; top:10px; width:100px; height:40px; padding:3px; border:2px solid; view-transition-name:box }
      #vertical { writing-mode:vertical-rl; width:30px; height:60px; padding:4px; border:1px solid; zoom:1.5 }
      #skipped { content-visibility:hidden; width:20px; height:20px }
    </style><div id="box">marker text</div><div id="vertical"></div>
    <div id="skipped"><div id="skipchild" style="width:10px;height:10px"></div></div><div id="none" style="display:none"></div>
    <svg width="100" height="100"><text x="0" y="20"><tspan id="tspan">SVG</tspan></text><rect id="rect" width="17" height="23"/><defs><linearGradient id="gradient"><stop id="stop"/></linearGradient></defs></svg>)HTML", "http://app.test/g3-dom-services"));
    page->layout();
    RefPtr<Document> document = findDocumentByURL("http://app.test/g3-dom-services");
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        RefPtr result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto& queries = DOMLayerRegistry::render().layoutQueries(*document);
    for (auto* id : { "box", "vertical", "none", "skipped", "skipchild", "tspan", "rect", "gradient", "stop" }) {
        auto& target = element(id);
        auto observation = ResizeObservation::create(target, ResizeObserverBoxOptions::ContentBox);
        auto actual = observation->elementSizeChanged();
        std::optional<ResizeObservation::BoxSizes> expected { ResizeObservation::BoxSizes { } };
        if (auto* svg = dynamicDowncast<SVGElement>(target); svg && svg->hasAssociatedSVGLayoutBox()) {
            LayoutSize size;
            if (auto rect = svg->getBoundingBox())
                size = LayoutSize(rect->size());
            expected = ResizeObservation::BoxSizes { size, size, size };
        } else if (CheckedPtr box = target.renderBox()) {
            if (box->isSkippedContent())
                expected = std::nullopt;
            else
                expected = ResizeObservation::BoxSizes {
                    Style::adjustLayoutSizeForAbsoluteZoom(box->contentBoxSize(), *box),
                    Style::adjustLayoutSizeForAbsoluteZoom(box->contentBoxLogicalSize(), *box),
                    Style::adjustLayoutSizeForAbsoluteZoom(box->logicalSize(), *box)
                };
        }
        CHECK(actual.has_value() == expected.has_value());
        if (expected) {
            CHECK(actual->contentBoxSize == expected->contentBoxSize);
            CHECK(actual->contentBoxLogicalSize == expected->contentBoxLogicalSize);
            CHECK(actual->borderBoxLogicalSize == expected->borderBoxLogicalSize);
            observation->updateObservationSize(*actual);
            CHECK(!observation->elementSizeChanged());
        }
    }
    auto& box = element("box");
    auto observation = ResizeObservation::create(box, ResizeObserverBoxOptions::BorderBox);
    auto sizes = observation->elementSizeChanged();
    CHECK(sizes && sizes->contentBoxSize.width() == 100);
    observation->updateObservationSize(*sizes);
    box.setAttributeWithoutSynchronization(HTMLNames::styleAttr, AtomString("width:120px"_s));
    page->layout();
    CHECK(observation->elementSizeChanged()->contentBoxSize.width() == 120);

    Ref callback = D2IntersectionCallback::create(*document);
    IntersectionObserver::Init init { Ref<Document>(*document), "0px"_s, "0px"_s, 0.0 };
    auto observerResult = IntersectionObserver::create(*document, WTF::move(callback), WTF::move(init));
    CHECK(!observerResult.hasException());
    Ref observer = observerResult.releaseReturnValue();
    observer->observe(box);
    CHECK(observer->updateObservations(document->host()->mainFrameContext()) == IntersectionObserver::NeedNotify::Yes);
    auto records = observer->takeRecords();
    CHECK(records.records.size() == 1);
    auto& record = records.records[0];
    CHECK(record->isIntersecting());
    CHECK(record->intersectionRatio() == 1);
    CHECK(record->boundingClientRect().width() == box.getBoundingClientRect()->width());
    CHECK(observer->updateObservations(document->host()->mainFrameContext()) == IntersectionObserver::NeedNotify::No);
    observer->disconnect();

    RefPtr text = dynamicDowncast<Text>(box.firstChild());
    CHECK(text && text->renderer());
    SimpleRange range { { *text, 0 }, { *text, text->length() } };
    auto expectedRects = boundingBoxes(RenderObject::absoluteTextQuads(range, RenderObject::BoundingRectBehavior::UseSelectionHeight));
    CHECK(!expectedRects.isEmpty());
    CHECK(queries.markerRects(*text, range) == expectedRects);
    CHECK(document->markers().addMarker(range, DocumentMarkerType::TextMatch));
    CHECK(!document->markers().renderedRectsForMarkers(DocumentMarkerType::TextMatch).isEmpty());

    CHECK(!std::holds_alternative<Document::SkipTransition>(document->resolveViewTransitionRule()));
    Ref transition = ViewTransition::setupCrossDocumentViewTransition(*document);
    transition->setupViewTransition();
    CHECK(transition->capturedNames().contains(AtomString("box"_s)));
    auto facts = transition->capturedElementFacts(AtomString("box"_s));
    CHECK(facts);
    CHECK(!transition->capturedElementFacts(AtomString("absent"_s)));
    CHECK(transition->phase() == ViewTransitionPhase::CapturingOldState);
    auto params = transition->takeViewTransitionParams();
    params->startTime = MonotonicTime::now();
    params->oldDocumentOrigin = &document->securityOrigin();
    CHECK(transition->capturedNames().isEmpty());
    transition->skipTransition();
    CHECK(transition->phase() == ViewTransitionPhase::Done);
    CHECK(!document->activeViewTransition());
    RefPtr inbound = ViewTransition::resolveInboundCrossDocumentViewTransition(*document, params.moveToUniquePtr());
    CHECK(inbound && inbound->capturedNames().contains(AtomString("box"_s)));
    inbound->activateViewTransition();
    CHECK(inbound->phase() == ViewTransitionPhase::Animating);
    CHECK(document->hasViewTransitionPseudoElementTree());
    page->layout();
    inbound->handleTransitionFrame();
    CHECK(inbound->phase() == ViewTransitionPhase::Done);
    CHECK(!document->activeViewTransition());

    auto& values = document->constantProperties().values();
    CHECK(values.size() == 9);
    CHECK(values.contains(AtomString("safe-area-inset-top"_s)));
    std::puts("G3 D2 DOM services: PASS");
}

static void checkDocumentLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    auto page = engine.createPage("g3-d1-plumbing", 240, 160);
    CHECK(page && page->loadHTML("<!doctype html><style>#box { width:80px; height:40px }</style><div id='box'></div>", "http://app.test/g3-d1"));
    page->layout();
    RefPtr<Document> document;
    Page::forEachPage([&](Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == "http://app.test/g3-d1"_s)
            document = frame->document();
    });
    CHECK(document);
    auto* style = document->extension(DocumentExtensionSlot::Style);
    auto* render = document->extension(DocumentExtensionSlot::Render);
    CHECK(style && render);
    CHECK(document->ensureExtension(DocumentExtensionSlot::Style) == style);
    CHECK(document->ensureExtension(DocumentExtensionSlot::Render) == render);
    auto& driver = DOMLayerRegistry::style().updateDriver(*document);
    CHECK(&driver == &DOMLayerRegistry::style().updateDriver(*document));
    CHECK(!driver.needsLayout());
    CHECK(!driver.hasPendingRenderTreeUpdate());
    CHECK(static_cast<RenderDocumentExtension*>(render)->renderView.get() == renderViewOf(*document));
    CHECK(&static_cast<StyleDocumentExtension*>(style)->scope.get() == &WebCore::Style::documentScope(*document));
    CHECK(static_cast<StyleDocumentExtension*>(style)->fontSelector.get() == document->fontSelector());
    document->scheduleFullStyleRebuild();
    CHECK(document->updateStyleIfNeeded());
    page->layout();
    CHECK(document->extension(DocumentExtensionSlot::Style) == style);
    CHECK(document->extension(DocumentExtensionSlot::Render) == render);

    WeakPtr<Style::Scope> weakScope;
    WeakPtr<FontSelector> weakFontSelector;
    {
        Ref isolated = Document::create(*document);
        CHECK(!isolated->extension(DocumentExtensionSlot::Animation));
        CHECK(!DocumentAnimationExtension::resolve(isolated));
        CHECK(!isolated->existingTimeline());
        CHECK(!isolated->timelinesController());
        CHECK(!isolated->extension(DocumentExtensionSlot::Animation));
        auto& timeline = isolated->timeline();
        auto* animation = isolated->extension(DocumentExtensionSlot::Animation);
        CHECK(animation);
        CHECK(DocumentAnimationExtension::resolve(isolated) == animation);
        CHECK(isolated->existingTimeline() == &timeline);
        CHECK(&isolated->ensureTimelinesController() == isolated->timelinesController());
        CHECK(isolated->ensureExtension(DocumentExtensionSlot::Animation) == animation);
        DOMLayerRegistry::animation().detachFromDocument(isolated);
        CHECK(!isolated->existingTimeline());
        CHECK(isolated->extension(DocumentExtensionSlot::Animation) == animation);
        weakFontSelector = isolated->fontSelector();
        CHECK(weakFontSelector);
        weakScope = Style::documentScope(isolated.get());
        CHECK(weakScope);
        isolated->stopActiveDOMObjects();
    }
    CHECK(!weakScope);
    CHECK(!weakFontSelector);
    // Detaching the page destroys the view at destroyRenderTree, while the retained
    // Document keeps its extension slots and driver until Document destruction.
    SingleThreadWeakPtr<RenderObject> weakView { renderViewOf(*document) };
    CHECK(weakView);
    page = nullptr;
    CHECK(!weakView);
    CHECK(!renderViewOf(*document));
    CHECK(document->extension(DocumentExtensionSlot::Render) == render);
    CHECK(document->extension(DocumentExtensionSlot::Style) == style);
    CHECK(&DOMLayerRegistry::style().updateDriver(*document) == &driver);
    CHECK(!driver.needsLayout());
    std::puts("D1 plumbing PASS: extension ownership, lazy animation resolvers, stable update driver, style lifetime");
}

// This fork has no <iframe>, <object> or <embed> element class. HTMLFrameOwnerElement::renderWidget() had no caller and no real
// owner, so G3 Z deleted it (with the Element::createElementRenderer virtual that this double used to build a widget renderer).
// The double stays as the one frame owner there is: its renderer is the ordinary one the render layer's generic factory case builds.
class PlumbingFrameOwner final : public WebCore::HTMLFrameOwnerElement {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(PlumbingFrameOwner);
public:
    static Ref<PlumbingFrameOwner> create(WebCore::Document& document)
    {
        return adoptRef(*new PlumbingFrameOwner(document));
    }

private:
    explicit PlumbingFrameOwner(WebCore::Document& document)
        : HTMLFrameOwnerElement(WebCore::QualifiedName { nullAtom(), "plumbingframe"_s, WebCore::HTMLNames::xhtmlNamespaceURI }, document) { }
    bool canLoadScriptURL(const URL&) const final { return false; }
};

// G3 H3: the HTML elements that H3 owns reach the render and style layers through the dom interfaces. Each check compares
// the interface with the legacy member it replaced (renderer classes, cached renderer state, geometry formulas) or with
// the state a document with the same final markup has, so that a missing renderer-kind case, notification or query fails.
static WTF::String h3LayoutSignature(WebCore::Document& document)
{
    using namespace WebCore;
    document.updateLayout();
    StringBuilder out;
    for (RefPtr element = ElementTraversal::firstWithin(document); element; element = ElementTraversal::next(*element)) {
        auto& id = element->getIdAttribute();
        if (id.isEmpty())
            continue;
        out.append(id, ':', element->renderer() ? element->renderer()->renderName() : "none"_s, ' ', element->offsetLeft(), ' ', element->offsetTop(), ' ', element->offsetWidth(), ' ', element->offsetHeight(), '\n');
    }
    return out.toString();
}

static void checkHtmlLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-html-layer";
    static const std::string markup = R"HTML(<!doctype html><html dir="rtl"><head><title>rtl title</title></head><body style="margin:0;height:2000px">
        <style>#pop:popover-open { color: rgb(1, 2, 3); }</style>
        <img id="img" src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7" width="20" height="10" alt="first alt">
        <img id="noimg" alt="only alt">
        <img id="dprimg" srcset="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7 2x" width="8" height="8">
        <img id="contentimg" src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7" style="content:'text'">
        <p>a<br id="br">b<wbr id="wbr">c<br id="contentbr" style="content:'x'"></p>
        <table id="tbl"><colgroup><col id="col" span="1" width="30"></colgroup><tr><td id="td1">x</td></tr><tr><td id="td2" colspan="1">y</td></tr></table>
        <ol id="ol" start="3"><li id="li1">a</li><li id="li2">b</li></ol>
        <map name="m"><area id="area" shape="rect" coords="0,0,10,10" href="#a"></map>
        <img id="mapped" usemap="#m" src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7" width="40" height="20" style="margin:5px 0 0 7px;zoom:2">
        <div style="position:absolute;top:300px"><span id="inabs">abs</span></div><span id="inflow">flow</span><div id="inflow2">z</div>
        <div id="pop" popover>pop</div>
        <iframe id="frame" width="50" height="50"></iframe></body></html>)HTML";
    auto page = engine.createPage("g3-html-layer", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(markup, url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto& queries = DOMLayerRegistry::render().layoutQueries(*document);

    // Renderer creation: rendererKind() selects the factory case of each element, and the renderer classes are the ones
    // the old createElementRenderer overrides made (the content property diverts to RenderElement::createFor).
    auto& img = downcast<HTMLImageElement>(element("img"));
    auto& noimg = downcast<HTMLImageElement>(element("noimg"));
    auto& contentimg = downcast<HTMLImageElement>(element("contentimg"));
    auto& mapped = downcast<HTMLImageElement>(element("mapped"));
    CHECK(static_cast<Element&>(img).rendererKind() == ElementRendererKind::HTMLImageElement);
    CHECK(element("br").rendererKind() == ElementRendererKind::HTMLBRElement);
    CHECK(element("wbr").rendererKind() == ElementRendererKind::HTMLWBRElement);
    CHECK(element("td1").rendererKind() == ElementRendererKind::Generic && element("ol").rendererKind() == ElementRendererKind::Generic);
    CHECK(is<RenderImage>(img.renderer()) && is<RenderImage>(noimg.renderer()) && is<RenderImage>(mapped.renderer()));
    CHECK(!is<RenderImage>(contentimg.renderer()));
    CHECK(element("br").renderer() && element("br").renderer()->isRenderLineBreak() && element("br").renderer()->isBR());
    CHECK(element("wbr").renderer() && element("wbr").renderer()->isRenderLineBreak() && element("wbr").renderer()->isWBR());
    {
        // The content property diverts to RenderElement::createFor only where the content data is supported.
        const auto* contentBRStyle = element("contentbr").renderStyle();
        CHECK(contentBRStyle);
        CHECK(is<RenderLineBreak>(element("contentbr").renderer()) == !RenderElement::isContentDataSupported(contentBRStyle->content()));
    }
    CHECK(img.imageDevicePixelRatio() == downcast<RenderImage>(*img.renderer()).imageDevicePixelRatio());
    // The facts answer isReplaced like the style read they replace.
    for (auto* image : { &img, &noimg, &contentimg, &mapped }) {
        const auto* style = image->renderStyle();
        CHECK(style);
        CHECK(static_cast<Element&>(*image).isReplaced(style) == !style->content().isData());
        CHECK(static_cast<Element&>(*image).isReplaced(nullptr));
    }
    CHECK(static_cast<Element&>(img).isReplaced(img.renderStyle()) && !static_cast<Element&>(contentimg).isReplaced(contentimg.renderStyle()));

    // didAttachRenderers: the renderer's image resource has the loader's image, and an image-less element is sized for its alt text.
    for (auto* image : { &img, &mapped })
        CHECK(downcast<RenderImage>(*image->renderer()).imageResource().cachedImage() == image->cachedImage());
    CHECK(!noimg.cachedImage() && !downcast<RenderImage>(*noimg.renderer()).imageResource().cachedImage());
    CHECK(downcast<RenderImage>(*noimg.renderer()).intrinsicSize() != LayoutSize());

    // Notifications: the cached renderer state follows the element at once (before any style or layout update).
    {
        auto& noimgRenderer = downcast<RenderImage>(*noimg.renderer());
        CHECK(noimgRenderer.altText() == "only alt"_s);
        noimg.setAttribute(HTMLNames::altAttr, "a longer alternative text"_s);
        CHECK(downcast<RenderImage>(*noimg.renderer()).altText() == "a longer alternative text"_s);
        // (The box of an image without a source keeps its size until the style changes: the alt text is restored.)
        noimg.setAttribute(HTMLNames::altAttr, "only alt"_s);
        CHECK(downcast<RenderImage>(*noimg.renderer()).altText() == "only alt"_s);
        img.setAttribute(HTMLNames::altAttr, "second alt"_s);
        CHECK(downcast<RenderImage>(*img.renderer()).altText() == "second alt"_s);
        // The density of the source candidate reaches the renderer, at creation and when the candidate changes.
        auto& dprimg = downcast<HTMLImageElement>(element("dprimg"));
        CHECK(dprimg.renderer() && is<RenderImage>(dprimg.renderer()));
        CHECK(dprimg.imageDevicePixelRatio() == 0.5f);
        CHECK(downcast<RenderImage>(*dprimg.renderer()).imageDevicePixelRatio() == 0.5f);
        dprimg.setAttribute(HTMLNames::srcsetAttr, "data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7 4x"_s);
        CHECK(dprimg.imageDevicePixelRatio() == 0.25f);
        CHECK(downcast<RenderImage>(*dprimg.renderer()).imageDevicePixelRatio() == 0.25f);
    }
    {
        auto& td2 = downcast<HTMLTableCellElement>(element("td2"));
        CHECK(downcast<RenderTableCell>(*td2.renderer()).colSpan() == 1);
        td2.setAttribute(HTMLNames::colspanAttr, "3"_s);
        CHECK(downcast<RenderTableCell>(*td2.renderer()).colSpan() == 3);
        td2.setAttribute(HTMLNames::rowspanAttr, "2"_s);
        CHECK(downcast<RenderTableCell>(*td2.renderer()).rowSpan() == 2);
        td2.setAttribute(HTMLNames::colspanAttr, "1"_s);
        td2.removeAttribute(HTMLNames::rowspanAttr);
        CHECK(downcast<RenderTableCell>(*td2.renderer()).colSpan() == 1 && downcast<RenderTableCell>(*td2.renderer()).rowSpan() == 1);

        auto& col = element("col");
        CHECK(downcast<RenderTableCol>(*col.renderer()).span() == 1);
        col.setAttribute(HTMLNames::spanAttr, "2"_s);
        CHECK(downcast<RenderTableCol>(*col.renderer()).span() == 2);
        col.setAttribute(HTMLNames::spanAttr, "1"_s);
        CHECK(downcast<RenderTableCol>(*col.renderer()).span() == 1);
        // A width the box does not have schedules layout; the width it has leaves the renderer alone.
        page->layout();
        CHECK(!col.renderer()->needsLayout());
        int currentWidth = downcast<RenderTableCol>(*col.renderer()).borderBoxWidth();
        col.setAttribute(HTMLNames::widthAttr, AtomString::number(currentWidth));
        CHECK(!col.renderer()->selfNeedsLayout());
        col.setAttribute(HTMLNames::widthAttr, AtomString::number(currentWidth + 17));
        CHECK(col.renderer()->selfNeedsLayout());
        page->layout();
    }
    {
        // The list items follow the list's attributes through the render layer.
        auto& ol = downcast<HTMLOListElement>(element("ol"));
        auto& li1 = downcast<RenderListItem>(*element("li1").renderer());
        auto& li2 = downcast<RenderListItem>(*element("li2").renderer());
        CHECK(li1.value() == 3 && li2.value() == 4);
        ol.setAttribute(HTMLNames::startAttr, "10"_s);
        CHECK(downcast<RenderListItem>(*element("li1").renderer()).value() == 10 && downcast<RenderListItem>(*element("li2").renderer()).value() == 11);
        ol.setAttribute(HTMLNames::reversedAttr, emptyAtom());
        CHECK(downcast<RenderListItem>(*element("li1").renderer()).value() == 10 && downcast<RenderListItem>(*element("li2").renderer()).value() == 9);
        CHECK(DOMLayerRegistry::render().orderedListItemCount(ol) == 2);
        ol.removeAttribute(HTMLNames::reversedAttr);
        ol.setAttribute(HTMLNames::startAttr, "3"_s);
        CHECK(downcast<RenderListItem>(*element("li1").renderer()).value() == 3 && downcast<RenderListItem>(*element("li2").renderer()).value() == 4);
    }

    // The same final markup gives the same boxes whether it was parsed or mutated into place.
    {
        auto signature = h3LayoutSignature(*document);
        CHECK(!signature.isEmpty());
        static constexpr const char* freshURL = "http://app.test/g3-html-layer-fresh";
        auto fresh = engine.createPage("g3-html-layer-fresh", 400, 300);
        CHECK(fresh);
        std::string freshMarkup = markup;
        auto replaceOnce = [&](const std::string& from, const std::string& to) {
            auto position = freshMarkup.find(from);
            CHECK(position != std::string::npos);
            freshMarkup.replace(position, from.size(), to);
        };
        replaceOnce("alt=\"first alt\"", "alt=\"second alt\"");
        replaceOnce(" 2x\" width=\"8\"", " 4x\" width=\"8\"");
        replaceOnce("width=\"30\"", "width=\"" + std::to_string(static_cast<int>(downcast<RenderTableCol>(*element("col").renderer()).borderBoxWidth()) + 17) + "\"");
        CHECK(fresh->loadHTML(freshMarkup, freshURL));
        fresh->layout();
        RefPtr<Document> freshDocument = findDocumentByURL(freshURL);
        CHECK(freshDocument);
        auto freshSignature = h3LayoutSignature(*freshDocument);
        if (freshSignature != signature)
            std::fprintf(stderr, "mutated:\n%s\nfresh:\n%s\n", signature.utf8().data(), freshSignature.utf8().data());
        CHECK(freshSignature == signature);
        fresh.reset();
    }

    // Geometry the DOM members read: the layer's answers are the formulas of the members they replaced.
    {
        CheckedPtr mappedBox = mapped.renderBox();
        CHECK(mappedBox);
        LayoutRect contentRect = mappedBox->contentBoxRect();
        auto size = queries.contentBoxSizeAdjustedForZoom(mapped);
        CHECK(size);
        CHECK(size->width() == Style::adjustLayoutUnitForAbsoluteZoom(contentRect.width(), *mappedBox).round());
        CHECK(size->height() == Style::adjustLayoutUnitForAbsoluteZoom(contentRect.height(), *mappedBox).round());
        CHECK(mapped.width() == static_cast<unsigned>(size->width()) && mapped.height() == static_cast<unsigned>(size->height()));
        CHECK(queries.contentBoxWidth(mapped) == std::optional<float> { mappedBox->contentBoxWidth().toFloat() });
        CHECK(!queries.contentBoxSizeAdjustedForZoom(element("inabs")) && !queries.contentBoxWidth(element("inabs")));
        CHECK(mapped.x() == static_cast<int>(mappedBox->localToAbsolute().x()) && mapped.y() == static_cast<int>(mappedBox->localToAbsolute().y()));
        CHECK(!element("inabs").renderBox() && element("inabs").renderer());

        // Area geometry: the rectangle of the area, scaled by the image's zoom and moved to its absolute position.
        auto& area = downcast<HTMLAreaElement>(element("area"));
        auto zoom = mappedBox->style().usedZoom();
        CHECK(zoom == 2.0f && queries.usedZoom(mapped) == zoom);
        FloatPoint absolutePosition = mappedBox->localToAbsolute();
        CHECK(queries.localToAbsolute(mapped, FloatPoint { }, CoordinateTransforms::Ignore) == absolutePosition);
        CHECK(queries.absoluteOutlineSize(mapped) == LayoutSize(mappedBox->absoluteOutlineBounds().size()));
        FloatRect expected { absolutePosition.x(), absolutePosition.y(), 10 * zoom, 10 * zoom };
        CHECK(area.computePath(mapped).fastBoundingRect() == expected);
        CHECK(area.computeRect(&mapped) == enclosingLayoutRect(expected));
        CHECK(area.computeRect(nullptr) == LayoutRect() && area.computeRect(&element("inabs")) == enclosingLayoutRect(FloatRect { element("inabs").renderer()->localToAbsolute().x(), element("inabs").renderer()->localToAbsolute().y(), 10, 10 }));
        CHECK(queries.absoluteToLocal(mapped, DoublePoint { absolutePosition }, CoordinateTransforms::Ignore) == FloatPoint { mappedBox->absoluteToLocal(DoublePoint { absolutePosition }) });
        // Focus changes of an area repaint the image the area belongs to (areaElementFocusDidChange): the view records the
        // repaint rectangles, and the focus change itself repaints nothing else before the next style update.
        {
            auto* trackedView = document->frameView();
            CHECK(trackedView);
            trackedView->setTracksRepaints(true);
            FloatRect imageBounds { mappedBox->absoluteBoundingBoxRect() };
            CHECK(!imageBounds.isEmpty());
            for (bool focused : { true, false }) {
                trackedView->resetTrackedRepaints();
                static_cast<Element&>(area).setFocus(focused, FocusVisibility::Visible);
                CHECK(area.focused() == focused);
                bool repaintedImage = false;
                for (auto& rect : trackedView->trackedRepaintRects())
                    repaintedImage = repaintedImage || rect.intersects(imageBounds);
                CHECK(repaintedImage);
                // A focus change that does not change the state (and the area of an image without a renderer) repaints nothing.
                trackedView->resetTrackedRepaints();
                static_cast<Element&>(area).setFocus(focused, FocusVisibility::Visible);
                CHECK(trackedView->trackedRepaintRects().isEmpty());
            }
            trackedView->setTracksRepaints(false);
        }

        // The cached image sizes: the layer passes the element's renderer to the image like the members did.
        for (auto* image : { &img, &mapped }) {
            CachedImage* cachedImage = image->cachedImage();
            CHECK(cachedImage);
            CachedImage::RendererInputs inputs;
            if (CheckedPtr renderer = image->renderer())
                inputs = { renderer->imageOrientation(), &renderer->cachedImageClient() };
            CHECK(queries.imageSizeForElement(*image, *cachedImage, 2) == cachedImage->imageSize(inputs, 2));
            CHECK(queries.unclampedIntrinsicImageSizeForElement(*image, *cachedImage, 0.5f) == cachedImage->unclampedImageSize(inputs, 1.0f, CachedImage::IntrinsicSize, 0.5f));
            CHECK(image->naturalWidth() == cachedImage->unclampedImageSize(inputs, 1.0f, CachedImage::IntrinsicSize, image->imageDevicePixelRatio()).width().toUnsigned());
        }

        // Table cells above, out-of-flow ancestors and the view.
        auto& td1 = element("td1");
        auto& td2 = element("td2");
        CHECK(queries.tableCellAbove(td1) == nullptr);
        auto& td2Renderer = downcast<RenderTableCell>(*td2.renderer());
        CheckedPtr above = td2Renderer.table()->cellAbove(&td2Renderer);
        CHECK(above && above->element() == &td1);
        CHECK(queries.tableCellAbove(td2) == &td1 && downcast<HTMLTableCellElement>(td2).cellAbove() == &td1 && !downcast<HTMLTableCellElement>(td1).cellAbove());
        CHECK(!queries.tableCellAbove(img));

        auto nearestOutOfFlow = [](const Node& node) -> RenderObject* {
            for (RenderObject* renderer = node.renderer(); renderer; renderer = renderer->containingBlock()) {
                if (renderer->isOutOfFlowPositioned())
                    return renderer;
            }
            return nullptr;
        };
        for (auto* first : { &element("inabs"), &element("inflow"), &element("inflow2"), &element("br") }) {
            for (auto* second : { &element("inabs"), &element("inflow"), &element("inflow2"), &element("pop") }) {
                bool expectedSame = !first->renderer() || !second->renderer() || nearestOutOfFlow(*first) == nearestOutOfFlow(*second);
                CHECK(queries.haveSameOutOfFlowAncestor(*first, *second) == expectedSame);
            }
        }
        CHECK(!queries.haveSameOutOfFlowAncestor(element("inabs"), element("inflow")) && queries.haveSameOutOfFlowAncestor(element("inflow"), element("inflow2")));

        auto* view = document->frameView();
        CHECK(view);
        auto viewSize = queries.visibleViewSize(*document);
        CHECK(viewSize && *viewSize == view->visibleSize());
        queries.setViewScrollPosition(*document, IntPoint { 0, 120 });
        CHECK(view->scrollPosition() == IntPoint(0, 120));
        queries.setViewScrollPosition(*document, IntPoint { });
        CHECK(view->scrollPosition() == IntPoint());
    }

    // A frame owner gets the ordinary renderer of the generic factory case (RenderElement::createFor, the body of the removed
    // Element::createElementRenderer): a renderer, no widget, and none after it leaves the tree.
    {
        auto body = document->bodyOrFrameset();
        CHECK(body);
        auto plainOwner = PlumbingFrameOwner::create(*document);
        CHECK(plainOwner->rendererKind() == ElementRendererKind::Generic);
        CHECK(body->appendChild(plainOwner).hasException() == false);
        page->layout();
        document->updateLayout();
        CHECK(plainOwner->renderer() && !plainOwner->renderer()->isRenderWidget());
        CHECK(!dynamicDowncast<RenderWidget>(plainOwner->renderer()));
        CHECK(!static_cast<HTMLFrameOwnerElement&>(plainOwner.get()).contentFrame());
        body->removeChild(plainOwner);
        page->layout();
        CHECK(!plainOwner->renderer());
    }

    // C1: the popover scopes invalidate through the dom classes: the :popover-open rule of the user agent style makes the
    // element render once it is open and removes the renderer when it closes.
    {
        auto& pop = downcast<HTMLElement>(element("pop"));
        CHECK(!pop.renderer());
        CHECK(!pop.showPopoverInternal().hasException());
        page->layout();
        CHECK(pop.renderer());
        CHECK(!pop.hidePopover().hasException());
        page->layout();
        CHECK(!pop.renderer());
    }

    // The title's direction is the writing-mode fact of its computed style.
    {
        RefPtr title = ElementTraversal::firstWithin(*document->head());
        CHECK(title && title->hasTagName(HTMLNames::titleTag));
        const auto* titleStyle = title->computedStyle();
        CHECK(titleStyle);
        CHECK(DOMLayerRegistry::style().facts().writingMode(*titleStyle).computedTextDirection() == titleStyle->writingMode().computedTextDirection());
        CHECK(document->titleWithDirection().string == "rtl title"_s);
        CHECK(document->titleWithDirection().direction == titleStyle->writingMode().computedTextDirection());
        CHECK(document->titleWithDirection().direction == TextDirection::RTL);
    }
    document = nullptr;
    page.reset();
    std::puts("H3 plumbing PASS: renderer kinds, renderer notifications, geometry queries, area/table/list/frame/popover/title paths");
}

// G3 H1: the input elements, input types, text controls and their shadow parts reach the render and style layers through the layer
// interfaces. Every check names the behaviour it protects; a wrong case in the renderer switch, a wrong custom-style registration or a
// wrong layout query fails here.
static void checkInputElementsLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-h1";
    auto page = engine.createPage("g3-h1", 600, 800);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style>
        #checkbox:checked { margin-left: 7px }
        #indet:indeterminate { margin-left: 9px }
        #ph:placeholder-shown { margin-left: 11px }
        #fixedw { width: 50px } #pctw { width: 50% }
        #hid { visibility: hidden } #coll { visibility: collapse }
        #cb { position: relative; margin-left: 10px; border: 3px solid black }
        </style><body style="margin:0">
        <input id="text" value="abc"><input id="password" type="password"><input id="email" type="email"><input id="url" type="url">
        <input id="tel" type="tel"><input id="number" type="number" value="3"><input id="search" type="search" value="q">
        <input id="button" type="button" value="b"><input id="submit" type="submit"><input id="reset" type="reset">
        <input id="file" type="file"><input id="image" type="image" alt="alt text" width="20" height="10">
        <input id="imgsrc" type="image" src="data:image/gif;base64,R0lGODlhAQABAAAAACwAAAAAAQABAAA=" width="20" height="10">
        <input id="sres" type="search">
        <input id="range" type="range" min="0" max="10" value="5" style="width:200px">
        <input id="vrange" type="range" style="-webkit-appearance: slider-vertical; width: 20px; height: 100px">
        <input id="checkbox" type="checkbox"><input id="indet" type="checkbox"><input id="radio" type="radio">
        <input id="color" type="color"><input id="date" type="date"><input id="localdate" type="datetime-local"><input id="month" type="month">
        <input id="time" type="time"><input id="week" type="week"><input id="hidden" type="hidden" value="h">
        <input id="ph" placeholder="p"><input id="listed" list="dl"><datalist id="dl"><option value="x"></datalist>
        <input id="hid" value="v"><input id="coll" value="v">
        <input id="nonebox" style="display:none">
        <textarea id="area" cols="10" rows="3" wrap="hard" style="width:80px;font:12px monospace">aaaa bbbb cccc dddd eeee ffff gggg</textarea>
        <div id="fixedw">x</div><div id="pctw">y</div>
        <div id="cb"><span id="cbinner">z</span></div>)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto input = [&](const char* id) -> HTMLInputElement& { return downcast<HTMLInputElement>(element(id)); };
    auto& queries = DOMLayerRegistry::render().layoutQueries(*document);
    auto& facts = DOMLayerRegistry::style().facts();

    // C4a: the renderer class of every input type (the switch of ElementRendererFactory+TextControls.cpp replaces the virtual
    // InputType::createInputRenderer), and every input element is created through its rendererKind().
    for (auto* id : { "text", "password", "email", "url", "tel", "number" }) {
        auto* renderer = element(id).renderer();
        CHECK(renderer && renderer->isRenderTextControlSingleLine() && !renderer->isRenderSearchField());
    }
    CHECK(element("search").renderer() && element("search").renderer()->isRenderSearchField());
    for (auto* id : { "button", "submit", "reset" })
        CHECK(element(id).renderer() && element(id).renderer()->isRenderButton());
    CHECK(element("file").renderer() && element("file").renderer()->isRenderFileUploadControl());
    CHECK(element("image").renderer() && element("image").renderer()->isRenderImage());
    CHECK(element("range").renderer() && element("range").renderer()->isRenderSlider());
    CHECK(element("vrange").renderer() && element("vrange").renderer()->isRenderSlider());
    for (auto* id : { "checkbox", "radio", "color", "date", "localdate", "month", "time", "week" }) {
        auto* renderer = element(id).renderer();
        CHECK(renderer && !renderer->isRenderTextControlSingleLine() && !renderer->isRenderButton() && !renderer->isRenderSlider()
            && !renderer->isRenderImage() && !renderer->isRenderFileUploadControl() && !renderer->isRenderSearchField());
    }
    CHECK(!element("hidden").renderer() && !element("nonebox").renderer());
    for (auto* id : { "text", "password", "search", "button", "file", "image", "range", "checkbox", "date", "hidden", "nonebox" })
        CHECK(element(id).rendererKind() == ElementRendererKind::HTMLInputElement);
    CHECK(element("area").rendererKind() == ElementRendererKind::HTMLTextAreaElement);
    CHECK(element("area").renderer() && element("area").renderer()->isRenderTextControlMultiLine());
    CHECK(element("cbinner").rendererKind() == ElementRendererKind::Generic);

    // C4a, C3: the shadow parts: kind, custom style kind, renderer class.
    auto shadowParts = [&](Element& host, auto&& visit) {
        RefPtr root = host.userAgentShadowRoot();
        CHECK(root);
        for (RefPtr node = root->firstChild(); node; node = NodeTraversal::next(*node, root.get())) {
            if (auto* part = dynamicDowncast<Element>(node.get()))
                visit(*part);
        }
    };
    {
        auto& text = input("text");
        RefPtr innerText = text.innerTextElement();
        CHECK(innerText && static_cast<Element&>(*innerText).rendererKind() == ElementRendererKind::TextControlInnerTextElement);
        CHECK(static_cast<Element&>(*innerText).customStyleKind() == CustomStyleKind::TextControlInnerTextElement);
        CHECK(innerText->renderer() && innerText->renderer()->isRenderTextControlInnerBlock());
        // The inner text style (createTextControlInnerTextStyle through the table): block, no wrapping, overflow hidden, ellipsis only unfocused.
        auto* style = innerText->renderStyle();
        CHECK(style && style->display() == Style::DisplayType::BlockFlow && style->overflowX() == Overflow::Hidden && style->overflowY() == Overflow::Hidden);
        CHECK(style->textWrapMode() == TextWrapMode::NoWrap && style->whiteSpaceCollapse() == WhiteSpaceCollapse::Preserve);
        auto& area = downcast<HTMLTextAreaElement>(element("area"));
        RefPtr areaInner = area.innerTextElement();
        CHECK(areaInner && areaInner->renderStyle() && areaInner->renderStyle()->display() == Style::DisplayType::BlockFlow);
        // RenderTextControl reads the same function when the control's style changes.
        CHECK(Style::createTextControlInnerTextStyle(text, *text.renderStyle()).display() == Style::DisplayType::BlockFlow);
    }
    {
        bool sawContainer = false;
        bool sawSpin = false;
        shadowParts(input("number"), [&](Element& part) {
            if (part.customStyleKind() == CustomStyleKind::TextControlInnerContainer) {
                sawContainer = true;
                CHECK(part.rendererKind() == ElementRendererKind::TextControlInnerContainer);
                CHECK(part.renderer());
            }
            if (part.isSpinButtonElement())
                sawSpin = true;
        });
        CHECK(sawContainer && sawSpin);
    }
    {
        // Inner element of the text field (flex-grow 1, ltr, read-only user-modify) when the field has a container.
        bool sawInner = false;
        shadowParts(input("number"), [&](Element& part) {
            if (part.customStyleKind() != CustomStyleKind::TextControlInnerElement)
                return;
            sawInner = true;
            auto* style = part.renderStyle();
            CHECK(style && style->display() == Style::DisplayType::BlockFlow && style->writingMode().computedTextDirection() == TextDirection::LTR);
            CHECK(style->usedUserModify() == UserModify::ReadOnly);
        });
        CHECK(sawInner);
    }
    {
        // Slider: container renderer class, thumb custom style mapping of the host's used appearance.
        for (auto* id : { "range", "vrange" }) {
            auto& slider = input(id);
            bool sawContainer = false;
            shadowParts(slider, [&](Element& part) {
                if (!part.isSliderContainerElement())
                    return;
                sawContainer = true;
                CHECK(part.rendererKind() == ElementRendererKind::SliderContainerElement);
                CHECK(part.renderer() && part.renderer()->isRenderSliderContainer());
            });
            CHECK(sawContainer);
            auto* thumb = slider.sliderThumbElement();
            CHECK(thumb && thumb->customStyleKind() == CustomStyleKind::SliderThumbElement && thumb->renderStyle());
            auto hostAppearance = slider.renderStyle()->usedAppearance();
            auto thumbAppearance = thumb->renderStyle()->usedAppearance();
            if (hostAppearance == StyleAppearance::SliderVertical)
                CHECK(thumbAppearance == StyleAppearance::SliderThumbVertical);
            else if (hostAppearance == StyleAppearance::SliderHorizontal)
                CHECK(thumbAppearance == StyleAppearance::SliderThumbHorizontal);
        }
        CHECK(input("range").renderStyle()->usedAppearance() == StyleAppearance::SliderHorizontal);
    }
    {
        // Placeholder: shown while the value is empty, hidden after; :placeholder-shown follows through the dom invalidation scope.
        auto& field = input("ph");
        Element* placeholder = nullptr;
        shadowParts(field, [&](Element& part) {
            if (part.customStyleKind() == CustomStyleKind::TextControlPlaceholderElement)
                placeholder = &part;
        });
        CHECK(placeholder && placeholder->renderer() && placeholder->renderStyle()->display() == Style::DisplayType::BlockFlow);
        CHECK(field.renderStyle()->marginLeft().tryFixed() && field.renderStyle()->marginLeft().tryFixed()->unresolvedValue() == 11);
        CHECK(!field.setValue("typed"_s).hasException());
        page->layout();
        CHECK(!placeholder->renderer());
        CHECK(!field.renderStyle()->marginLeft().tryFixed() || field.renderStyle()->marginLeft().tryFixed()->unresolvedValue() != 11);
        CHECK(!field.setValue(emptyString()).hasException());
        page->layout();
        CHECK(placeholder->renderer());
    }
    {
        // Search field: the cancel button's custom style hides it while the field is empty; the results button kind.
        auto& search = input("search");
        Element* cancel = nullptr;
        Element* results = nullptr;
        shadowParts(search, [&](Element& part) {
            if (part.customStyleKind() == CustomStyleKind::SearchFieldCancelButtonElement)
                cancel = &part;
            if (part.customStyleKind() == CustomStyleKind::SearchFieldResultsButtonElement)
                results = &part;
        });
        // The results button exists only when the searchInputResultsAttribute setting is on (off in Margen); the cancel button always does.
        CHECK(cancel);
        CHECK(!results || results->renderer());
        CHECK(cancel->renderStyle() && cancel->renderStyle()->usedVisibility() == Visibility::Visible);
        CHECK(!search.setValue(emptyString()).hasException());
        page->layout();
        CHECK(cancel->renderStyle() && cancel->renderStyle()->usedVisibility() == Visibility::Hidden);
        // RenderSearchField::updateCancelButtonVisibility() through the renderer handle: a value set without a style update is applied.
        CHECK(!search.setValue("again"_s).hasException());
        auto* handle = search.rendererHandle();
        CHECK(handle && handle->isSearchFieldRenderer() && handle->isBoxRenderer());
        handle->elementStateDidChange(ElementRendererUpdate::CancelButtonVisibility);
        CHECK(cancel->renderStyle()->usedVisibility() == Visibility::Visible);
        // SearchPopupToggle with maxResults() == 0 (no recent searches menu) shows nothing.
        CHECK(search.maxResults() <= 0);
        handle->elementStateDidChange(ElementRendererUpdate::SearchPopupToggle);
        CHECK(!downcast<RenderSearchField>(*search.renderer()).popupIsVisible());
        // SearchPopupToggle with a results attribute takes the show branch (maxResults() > 0). The attribute is parsed only while
        // searchInputResultsAttributeEnabled is on (off in Margen), so the setting is on just for this attribute. Margen's chrome client
        // is the empty one, whose search popup is disabled, so RenderSearchField::showPopup() returns before it becomes visible.
        auto& resultsSearch = input("sres");
        CHECK(resultsSearch.maxResults() <= 0);
        document->page()->settings().setSearchInputResultsAttributeEnabled(true);
        resultsSearch.setAttributeWithoutSynchronization(HTMLNames::resultsAttr, "5"_s);
        document->page()->settings().setSearchInputResultsAttributeEnabled(false);
        CHECK(resultsSearch.maxResults() == 5);
        auto* resultsHandle = resultsSearch.rendererHandle();
        CHECK(resultsHandle && resultsHandle->isSearchFieldRenderer());
        resultsHandle->elementStateDidChange(ElementRendererUpdate::SearchPopupToggle);
        CHECK(!downcast<RenderSearchField>(*resultsSearch.renderer()).popupIsVisible());
        // The other renderers ignore the search operations.
        auto* textHandle = element("text").rendererHandle();
        CHECK(textHandle && !textHandle->isSearchFieldRenderer());
        textHandle->elementStateDidChange(ElementRendererUpdate::CancelButtonVisibility);
        textHandle->elementStateDidChange(ElementRendererUpdate::SearchPopupToggle);
        textHandle->updateSearchPopup(nullAtom(), { });
        // UpdateFromElement reaches RenderObject::updateFromElement() of every class (the base default is empty, so a class whose
        // override is not reached by the notification shows no effect; the two checks below fail on an empty RenderObject default).
        for (auto* id : { "text", "search", "button", "file", "image", "range", "checkbox", "area" })
            element(id).rendererHandle()->elementStateDidChange(ElementRendererUpdate::UpdateFromElement);
        // RenderSearchField::updateFromElement() applies the cancel button visibility of the current value.
        CHECK(!search.setValue(emptyString()).hasException());
        page->layout();
        CHECK(cancel->renderStyle()->usedVisibility() == Visibility::Hidden);
        CHECK(!search.setValue("third"_s).hasException());
        CHECK(cancel->renderStyle()->usedVisibility() == Visibility::Hidden);
        handle->elementStateDidChange(ElementRendererUpdate::UpdateFromElement);
        CHECK(cancel->renderStyle()->usedVisibility() == Visibility::Visible);
    }
    {
        // HTMLInputElement::setCanReceiveDroppedFiles() -> UpdateFromElement -> RenderFileUploadControl::updateFromElement()
        // activates and deactivates the upload button (the input in the file input's user agent shadow root).
        auto& file = input("file");
        Element* uploadButton = nullptr;
        shadowParts(file, [&](Element& part) {
            if (is<HTMLInputElement>(part))
                uploadButton = &part;
        });
        CHECK(uploadButton && !uploadButton->active() && !file.canReceiveDroppedFiles());
        file.setCanReceiveDroppedFiles(true);
        CHECK(file.canReceiveDroppedFiles() && uploadButton->active());
        file.setCanReceiveDroppedFiles(false);
        CHECK(!uploadButton->active());
    }
    {
        // Image input operations through the handle: alt text (ImageInputType::attributeChanged) and the image resource (attach()).
        auto& image = input("image");
        auto& renderImage = downcast<RenderImage>(*image.renderer());
        CHECK(renderImage.altText() != "changed alt"_s);
        image.setAttributeWithoutSynchronization(HTMLNames::altAttr, "changed alt"_s);
        CHECK(renderImage.altText() == "changed alt"_s);

        auto& withSource = input("imgsrc");
        auto& sourceRenderer = downcast<RenderImage>(*withSource.renderer());
        auto* cached = sourceRenderer.imageResource().cachedImage();
        CHECK(cached); // ImageInputType::attach() gave the render image the loader's image
        auto* sourceHandle = withSource.rendererHandle();
        CHECK(sourceHandle);
        sourceHandle->attachImageResource(nullptr, ImageResourceAttach::Always);
        CHECK(!sourceRenderer.imageResource().cachedImage());
        sourceHandle->attachImageResource(cached, ImageResourceAttach::Always);
        CHECK(sourceRenderer.imageResource().cachedImage() == cached);
        // Other renderers ignore the image operations.
        auto* textHandle = element("text").rendererHandle();
        textHandle->elementStateDidChange(ElementRendererUpdate::AltTextChanged);
        CHECK(!textHandle->attachImageResource(cached, ImageResourceAttach::Always));
    }
    {
        // C3: every H1 custom-style kind is registered with the body the element's virtual used to be (the results button
        // kind too, although its element is never created while searchInputResultsAttribute is off).
        CHECK(!Style::customStyleResolver(CustomStyleKind::None));
        CHECK(Style::customStyleResolver(CustomStyleKind::TextControlInnerContainer) == Style::resolveTextControlInnerContainerStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::TextControlInnerElement) == Style::resolveTextControlInnerElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::TextControlInnerTextElement) == Style::resolveTextControlInnerTextElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::TextControlPlaceholderElement) == Style::resolveTextControlPlaceholderElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::SearchFieldResultsButtonElement) == Style::resolveSearchFieldResultsButtonElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::SearchFieldCancelButtonElement) == Style::resolveSearchFieldCancelButtonElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::SliderThumbElement) == Style::resolveSliderThumbElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::DataListButtonElement) == Style::resolveDataListButtonElementStyle);
        CHECK(Style::customStyleResolver(CustomStyleKind::DateTimeFieldElement) == Style::resolveDateTimeFieldElementStyle);
    }
    {
        // Date and time fields: custom style kind and the minimum inline size measured from the field's samples.
        unsigned fields = 0;
        shadowParts(input("date"), [&](Element& part) {
            if (part.customStyleKind() != CustomStyleKind::DateTimeFieldElement)
                return;
            ++fields;
            auto& field = static_cast<DateTimeFieldElement&>(part);
            CHECK(field.minInlineSizeSamples().size() >= 2);
            auto* style = part.renderStyle();
            CHECK(style);
            auto minWidth = style->logicalMinWidth().tryFixed();
            CHECK(minWidth && minWidth->unresolvedValue() > 0);
        });
        CHECK(fields >= 3);
    }

    // C7: the theme reads of the inputs go through FormControlTheme (RenderTheme::singleton() is its implementation).
    {
        auto& theme = DOMLayerRegistry::render().formControlTheme();
        CHECK(&theme == static_cast<FormControlTheme*>(&element("text").renderer()->theme()));
        CHECK(theme.shouldHaveSpinButton(input("number")));
    }

    // C1: the dom invalidation scopes of the input elements invalidate style (":checked", ":indeterminate").
    {
        auto& checkbox = input("checkbox");
        auto before = checkbox.renderStyle()->marginLeft().tryFixed();
        CHECK(!before || before->unresolvedValue() != 7);
        checkbox.setChecked(true);
        page->layout();
        CHECK(checkbox.renderStyle()->marginLeft().tryFixed() && checkbox.renderStyle()->marginLeft().tryFixed()->unresolvedValue() == 7);
        checkbox.setChecked(false);
        page->layout();
        CHECK(!checkbox.renderStyle()->marginLeft().tryFixed() || checkbox.renderStyle()->marginLeft().tryFixed()->unresolvedValue() != 7);
        auto& indeterminate = input("indet");
        indeterminate.setIndeterminate(true);
        page->layout();
        CHECK(indeterminate.renderStyle()->marginLeft().tryFixed() && indeterminate.renderStyle()->marginLeft().tryFixed()->unresolvedValue() == 9);
    }

    // Facts (P0b): a hidden element is told from a collapsed one, and the fixed logical width is resolved.
    {
        CHECK(facts.isVisibilityHidden(*element("hid").renderStyle()));
        CHECK(!facts.isVisibilityHidden(*element("coll").renderStyle()));
        CHECK(!facts.isVisibilityHidden(*element("text").renderStyle()));
        CHECK(facts.defaultStyle().display() == Style::DisplayType::InlineFlow);
        CHECK(&facts.defaultStyle() == &facts.defaultStyle());
        auto fixed = facts.fixedLogicalWidthResolvingZoom(*element("fixedw").renderStyle());
        CHECK(fixed && *fixed == 50);
        CHECK(!facts.fixedLogicalWidthResolvingZoom(*element("pctw").renderStyle()));
        CHECK(!facts.fixedLogicalWidthResolvingZoom(*element("cbinner").renderStyle()));
    }

    // Layout queries (P0b) against the renderer calls they stand for.
    {
        const DocumentLayoutQueries& constQueries = queries;
        CHECK(constQueries.rootFrameID(*document) == document->frameView()->rootFrameID());
        Ref isolated = Document::create(*document);
        CHECK(!isolated->frameView());
        CHECK(!constQueries.rootFrameID(isolated));
        isolated->stopActiveDOMObjects();
        for (auto* id : { "text", "range", "image", "area", "date" })
            CHECK(queries.absoluteBoundingBoxRect(element(id)) == element(id).renderer()->absoluteBoundingBoxRect());
        CHECK(queries.absoluteBoundingBoxRect(element("nonebox")).isEmpty());
        CHECK(!queries.zoomAdjustedContentBoxWidth(element("nonebox")) && !queries.zoomAdjustedContentBoxHeight(element("nonebox")));
        auto imageWidth = queries.zoomAdjustedContentBoxWidth(element("image"));
        auto imageHeight = queries.zoomAdjustedContentBoxHeight(element("image"));
        CHECK(imageWidth && imageHeight && *imageWidth == input("image").width() && *imageHeight == input("image").height());
        CHECK(*imageWidth == 20 && *imageHeight == 10);

        // hasNonEmptyBorderBoxHeight is renderBox() && borderBoxHeight().
        CHECK(queries.hasNonEmptyBorderBoxHeight(*input("text").innerTextElement()));
        CHECK(!queries.hasNonEmptyBorderBoxHeight(element("nonebox")));

        // The containing block of a positioned container: location plus borders.
        {
            auto& inner = element("cbinner");
            auto& container = element("cb");
            auto origin = queries.containingBlockBorderBoxOrigin(inner);
            CHECK(origin);
            auto* box = container.renderBox();
            CHECK(box);
            auto location = box->localToAbsolute();
            CHECK(origin->width() == location.x() + box->borderLeft() && origin->height() == location.y() + box->borderTop());
            CHECK(!queries.containingBlockBorderBoxOrigin(element("nonebox")));
        }

        // Soft line breaks of a wrapping textarea: the lines of its inner text minus the last, and the submitted value has them as newlines.
        {
            auto& area = downcast<HTMLTextAreaElement>(element("area"));
            RefPtr innerText = area.innerTextElement();
            auto breaks = queries.softLineBreakPositions(*innerText);
            CHECK(breaks && breaks->size() >= 2);
            unsigned lines = 0;
            for (auto line = InlineIterator::firstLineBoxFor(downcast<RenderBlockFlow>(*innerText->renderer())); line; line.traverseNext())
                ++lines;
            CHECK(breaks->size() == lines - 1);
            for (auto& position : *breaks)
                CHECK(position.node && position.node->isTextNode() && position.offset > 0);
            auto formData = DOMFormData::create(nullptr, PAL::UTF8Encoding());
            element("area").setAttributeWithoutSynchronization(HTMLNames::nameAttr, "a"_s);
            CHECK(static_cast<FormListedElement&>(area).appendFormData(formData));
            String submitted;
            for (auto& item : formData->items())
                submitted = std::get<String>(item.data);
            CHECK(submitted.contains('\n'));
            CHECK(submitted.removeCharacters([](char16_t c) { return c == '\n'; }) == area.value().get());
            // No renderer, no line boxes.
            CHECK(!queries.softLineBreakPositions(element("nonebox")));
        }

        // Slider: the track position the thumb is dragged to.
        {
            auto& slider = input("range");
            auto* thumb = slider.sliderThumbElement();
            auto* track = slider.sliderTrackElement();
            CHECK(thumb && track && thumb->renderBox() && track->renderBox());
            auto trackRect = track->renderer()->absoluteBoundingBoxRect();
            auto mid = LayoutPoint(trackRect.x() + trackRect.width() / 2, trackRect.y() + trackRect.height() / 2);
            auto position = queries.sliderThumbPositionFromPoint(slider, *thumb, *track, mid);
            CHECK(position && !position->isVertical);
            auto* thumbBox = thumb->renderBox();
            auto* trackBox = track->renderBox();
            CHECK(position->trackLength == trackBox->contentBoxWidth() - thumbBox->borderBoxWidth());
            CHECK(position->isInlineFlipped == (thumbBox->writingMode().isInlineFlipped()));
            // Dragging: the value follows the pointer, clamped at both ends.
            auto& range = downcast<SliderThumbElement>(*thumb);
            range.setPositionFromPoint(LayoutPoint(trackRect.x() - 500, mid.y()));
            CHECK(slider.value().get() == "0"_s);
            range.setPositionFromPoint(LayoutPoint(trackRect.maxX() + 500, mid.y()));
            CHECK(slider.value().get() == "10"_s);
            range.setPositionFromPoint(mid);
            auto middle = parseInteger<int>(slider.value().get()).value_or(-1);
            CHECK(middle >= 4 && middle <= 6);
            range.setPositionFromPoint(LayoutPoint(trackRect.x() + trackRect.width() * 3 / 4, mid.y()));
            CHECK(parseInteger<int>(slider.value().get()).value_or(-1) > middle);
            // A vertical slider measures along y.
            auto& vertical = input("vrange");
            auto* vthumb = vertical.sliderThumbElement();
            auto* vtrack = vertical.sliderTrackElement();
            CHECK(vthumb && vtrack);
            auto vposition = queries.sliderThumbPositionFromPoint(vertical, *vthumb, *vtrack, LayoutPoint(0, 0));
            CHECK(vposition && vposition->isVertical);
            CHECK(vposition->trackLength == vtrack->renderBox()->contentBoxHeight() - vthumb->renderBox()->borderBoxHeight());
            CHECK(!queries.sliderThumbPositionFromPoint(slider, *thumb, element("nonebox"), mid));
        }

        // Number spin button: where the pointer is, and the width the decoration adds.
        {
            auto& number = input("number");
            auto* spin = number.innerSpinButtonElement();
            CHECK(spin && spin->renderBox());
            auto* spinBox = spin->renderBox();
            auto spinRect = spinBox->absoluteBoundingBoxRect();
            auto top = queries.spinButtonPointerHit(*spin, DoublePoint(spinRect.x() + spinRect.width() / 2.0, spinRect.y() + 1.0));
            auto bottom = queries.spinButtonPointerHit(*spin, DoublePoint(spinRect.x() + spinRect.width() / 2.0, spinRect.maxY() - 1.0));
            auto outside = queries.spinButtonPointerHit(*spin, DoublePoint(spinRect.x() - 40.0, spinRect.y() - 40.0));
            CHECK(top && bottom && outside);
            CHECK(top->isInsideBorderBox && bottom->isInsideBorderBox && !outside->isInsideBorderBox);
            switch (spinBox->theme().innerSpinButtonLayout(*spinBox)) {
            case RenderTheme::InnerSpinButtonLayout::Vertical:
                CHECK(top->isUpPart && !bottom->isUpPart);
                break;
            case RenderTheme::InnerSpinButtonLayout::HorizontalUpLeft:
            case RenderTheme::InnerSpinButtonLayout::HorizontalUpRight:
                CHECK(top->isUpPart == bottom->isUpPart);
                break;
            }
            CHECK(!queries.spinButtonPointerHit(element("nonebox"), DoublePoint(0, 0)));

            float expected = spinBox->borderAndPaddingLogicalWidth();
            auto& spinStyle = *spin->computedStyle();
            if (auto fixed = spinStyle.logicalWidth().tryFixed())
                expected += fixed->resolveZoom(spinStyle.usedZoomForLength());
            else if (auto percentage = spinStyle.logicalWidth().tryPercentage()) {
                if (percentage->unresolvedValue() != 100.f)
                    expected += 100.f * percentage->unresolvedValue() / (100 - percentage->unresolvedValue());
            }
            CHECK(queries.spinButtonDecorationWidth(*spin, 100.f) == expected);
            CHECK(expected > 0);
            CHECK(queries.spinButtonDecorationWidth(element("nonebox"), 100.f) == 0);
        }

        // A text field's inner text is scrolled back to its start on blur (to its end for an inline-flipped writing mode).
        {
            auto& text = input("text");
            RefPtr innerText = text.innerTextElement();
            auto* innerBox = innerText->renderBox();
            CHECK(innerBox);
            CHECK(queries.resetTextFieldInnerScrollOnBlur(text, *innerText));
            CHECK(innerText->scrollLeft() == 0);
            CHECK(!queries.resetTextFieldInnerScrollOnBlur(element("nonebox"), *innerText));
        }

        // The renderer password text read: the first RenderText below the control (the field's text), none for an element without one.
        CHECK(queries.renderedTextOfFirstText(input("text")).has_value());
        CHECK(!queries.renderedTextOfFirstText(element("nonebox")));
    }
    std::puts("H1 plumbing PASS: input renderer switch, shadow part kinds and custom style, handle operations, facts, layout queries, slider drag");
}

// G3 H2: select, button, fieldset, progress and meter through the layer interfaces. Every check compares the interface's answer
// with what the direct renderer or style call answers, or observes a renderer effect that only the renderer's
// elementStateDidChange() override can produce, so a wrong factory case, a missing override or a wrong operation fails here.
static void checkFormControlLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-form-controls";
    auto page = engine.createPage("g3-form-controls", 400, 400);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><body style="margin:0">
        <select id="menu"><option>a</option><option selected>bb</option></select>
        <select id="list" size="3" multiple><option>a</option><option>b</option><option>c</option><option>d</option><option>e</option></select>
        <select id="hidden" style="display:none"><option>h</option></select>
        <select id="upper" style="text-transform:uppercase"><option>abc</option></select>
        <select id="endsel" style="text-align:end"><option>e</option></select>
        <select id="rtlsel" dir="rtl"><option>r</option></select>
        <button id="btn">b</button><button id="flexbtn" style="display:flex">f</button><button id="gridbtn" style="display:grid">g</button>
        <fieldset id="fs"><legend>l</legend>x</fieldset><fieldset id="fsinline" style="display:inline">y</fieldset>
        <progress id="pr" value="3" max="10"></progress><progress id="prnone" value="3" max="10" style="appearance:none"></progress>
        <meter id="mt" value="5" min="0" max="10"></meter><meter id="mtnone" value="5" min="0" max="10" style="appearance:none"></meter>
        <details id="det"><summary id="sum">s</summary>d</details>
        <input id="srchEmpty" type="search"><input id="srchFull" type="search" value="abc"><input id="upload" type="file">)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto& operations = DOMLayerRegistry::render().formControlRenderers();

    // rendererKind() and the renderer class the factory switch builds for it.
    CHECK(element("menu").rendererKind() == ElementRendererKind::HTMLSelectElement);
    CHECK(element("list").rendererKind() == ElementRendererKind::HTMLSelectElement);
    CHECK(element("btn").rendererKind() == ElementRendererKind::HTMLButtonElement);
    CHECK(element("fs").rendererKind() == ElementRendererKind::HTMLFieldSetElement);
    CHECK(element("pr").rendererKind() == ElementRendererKind::HTMLProgressElement);
    CHECK(element("mt").rendererKind() == ElementRendererKind::HTMLMeterElement);
    CHECK(element("det").rendererKind() == ElementRendererKind::Generic);
    CHECK(element("sum").rendererKind() == ElementRendererKind::Generic);
    CHECK(is<RenderMenuList>(element("menu").renderer()) && !is<RenderListBox>(element("menu").renderer()));
    CHECK(is<RenderListBox>(element("list").renderer()) && !is<RenderMenuList>(element("list").renderer()));
    CHECK(is<RenderButton>(element("btn").renderer()));
    CHECK(element("flexbtn").renderer() && !is<RenderButton>(element("flexbtn").renderer()) && element("flexbtn").renderer()->isRenderFlexibleBox());
    CHECK(element("gridbtn").renderer() && !is<RenderButton>(element("gridbtn").renderer()) && element("gridbtn").renderer()->isRenderGrid());
    CHECK(is<RenderBlockFlow>(element("fs").renderer()));
    CHECK(is<RenderBlockFlow>(element("fsinline").renderer()) && !is<RenderInline>(element("fsinline").renderer()));
    CHECK(is<RenderProgress>(element("pr").renderer()) == element("pr").renderer()->style().hasUsedAppearance());
    CHECK(is<RenderProgress>(element("pr").renderer()));
    CHECK(element("prnone").renderer() && !is<RenderProgress>(element("prnone").renderer()));
    for (const char* id : { "mt", "mtnone" }) {
        auto& meter = element(id);
        CHECK(meter.renderer());
        CHECK(is<RenderMeter>(meter.renderer()) == RenderTheme::singleton().supportsMeter(meter.renderer()->style().usedAppearance()));
    }
    CHECK(!is<RenderMeter>(element("mtnone").renderer()));

    // hasRendererOfClass agrees with the downcast it replaces, for every element and class, and for an element without a renderer.
    for (const char* id : { "menu", "list", "hidden", "btn", "pr", "prnone", "mt", "mtnone", "fs", "det" }) {
        auto& node = element(id);
        CHECK(operations.hasRendererOfClass(node, FormControlRendererClass::ListBox) == is<RenderListBox>(node.renderer()));
        CHECK(operations.hasRendererOfClass(node, FormControlRendererClass::MenuList) == is<RenderMenuList>(node.renderer()));
        CHECK(operations.hasRendererOfClass(node, FormControlRendererClass::Progress) == is<RenderProgress>(node.renderer()));
        CHECK(operations.hasRendererOfClass(node, FormControlRendererClass::Meter) == is<RenderMeter>(node.renderer()));
    }
    CHECK(operations.hasRendererOfClass(element("menu"), FormControlRendererClass::MenuList));
    CHECK(operations.hasRendererOfClass(element("list"), FormControlRendererClass::ListBox));
    CHECK(operations.hasRendererOfClass(element("pr"), FormControlRendererClass::Progress));
    CHECK(!element("hidden").renderer());
    CHECK(!operations.listBoxSize(element("hidden")) && operations.listBoxIndexAtOffset(element("hidden"), IntSize(1, 1)) == -1);
    CHECK(!operations.listBoxCanBeScrolledAndHasScrollableArea(element("hidden")));
    CHECK(operations.absoluteBoundingBoxRect(element("hidden")).isEmpty() && operations.absoluteBoundingBoxRectIgnoringTransforms(element("hidden")).isEmpty());
    CHECK(!operations.hostWindow(element("hidden")));

    // List box operations are the RenderListBox members.
    {
        auto& list = element("list");
        auto& renderListBox = downcast<RenderListBox>(*list.renderer());
        // scrollTop() is private on RenderListBox; the virtual is public on RenderBox.
        auto scrollTop = [&] { return static_cast<RenderBox&>(renderListBox).scrollTop(); };
        CHECK(operations.listBoxSize(list) == std::optional<unsigned> { renderListBox.size() });
        CHECK(renderListBox.size() == 3);
        CHECK(!operations.listBoxSize(element("menu")));
        for (int y : { 0, 5, 12, 25, 40, 90 }) {
            CHECK(operations.listBoxIndexAtOffset(list, IntSize(4, y)) == renderListBox.listIndexAtOffset(LayoutSize(4, y)));
        }
        CHECK(operations.listBoxIndexAtOffset(element("menu"), IntSize(4, 5)) == -1);
        CHECK(operations.listBoxCanBeScrolledAndHasScrollableArea(list) == renderListBox.canBeScrolledAndHasScrollableArea());
        CHECK(renderListBox.canBeScrolledAndHasScrollableArea());
        CHECK(!operations.listBoxCanBeScrolledAndHasScrollableArea(element("menu")));
        // Revealing the last item scrolls the box; the operation does what the member does.
        int before = scrollTop();
        operations.listBoxScrollToRevealItem(list, 4);
        int viaOperation = scrollTop();
        CHECK(viaOperation > before);
        renderListBox.scrollToRevealElementAtListIndex(0);
        CHECK(scrollTop() == before);
        renderListBox.scrollToRevealElementAtListIndex(4);
        CHECK(scrollTop() == viaOperation);
        operations.listBoxScrollToRevealItem(list, 0);
        CHECK(scrollTop() == before);
        operations.listBoxScrollToRevealItem(element("menu"), 4); // no list box: nothing happens
    }

    // Menu list operations, geometry and the autoscroll renderer.
    {
        auto& menu = element("menu");
        auto& renderMenuList = downcast<RenderMenuList>(*menu.renderer());
        Color viaOperation;
        bool customViaOperation = true;
        Color direct;
        bool customDirect = true;
        operations.menuListItemBackgroundColor(menu, 1, viaOperation, customViaOperation);
        renderMenuList.getItemBackgroundColor(1, direct, customDirect);
        CHECK(viaOperation == direct && customViaOperation == customDirect);
        customViaOperation = true;
        operations.menuListItemBackgroundColor(element("list"), 1, viaOperation, customViaOperation);
        CHECK(customViaOperation); // not a menu list: untouched
        CHECK(operations.absoluteBoundingBoxRect(menu) == renderMenuList.absoluteBoundingBoxRect());
        CHECK(operations.absoluteBoundingBoxRectIgnoringTransforms(menu) == renderMenuList.absoluteBoundingBoxRectIgnoringTransforms());
        CHECK(!operations.absoluteBoundingBoxRect(menu).isEmpty());
        CHECK(operations.isAutoscrollRenderer(menu, &renderMenuList));
        CHECK(!operations.isAutoscrollRenderer(element("list"), &renderMenuList));
        CHECK(!operations.isAutoscrollRenderer(menu, nullptr));
        CHECK(operations.isAutoscrollRenderer(element("hidden"), nullptr));
        CHECK(operations.hostWindow(menu) == renderMenuList.hostWindow());
        auto& upper = element("upper");
        CHECK(upper.renderer());
        CHECK(operations.applyTextTransform(upper.renderer()->style(), "abc"_s) == "ABC"_s);
        CHECK(operations.applyTextTransform(menu.renderer()->style(), "abc"_s) == applyTextTransform(menu.renderer()->style(), "abc"_s));
        CHECK(downcast<HTMLSelectElement>(upper).itemText(0) == "ABC"_s);
    }

    // The popup styles read the style through the facts and the geometry through the operations.
    {
        auto& menu = downcast<HTMLSelectElement>(element("menu"));
        const auto& style = menu.renderer()->style();
        auto menuStyle = menu.menuStyle();
        CHECK(menuStyle.foregroundColor() == style.visitedDependentColorApplyingColorFilter());
        CHECK(menuStyle.backgroundColor() == style.visitedDependentBackgroundColorApplyingColorFilter());
        CHECK(menuStyle.isVisible() == (style.usedVisibility() == Visibility::Visible));
        CHECK(menuStyle.isDisplayNone() == (style.display() == Style::DisplayType::None));
        CHECK(menuStyle.hasDefaultAppearance() == (style.hasUsedAppearance() && style.usedAppearance() == StyleAppearance::Menulist));
        CHECK(menuStyle.textDirection() == style.writingMode().bidiDirection());
        auto bounds = menu.renderer()->absoluteBoundingBoxRectIgnoringTransforms();
        CHECK(menuStyle.menuSize() == RenderTheme::singleton().popupMenuSize(style, bounds));
        auto itemStyle = menu.itemStyle(1);
        auto* optionStyle = menu.listItems()[1]->computedStyleForEditability();
        CHECK(optionStyle);
        CHECK(itemStyle.foregroundColor() == optionStyle->visitedDependentColorApplyingColorFilter());
        CHECK(itemStyle.isVisible() == (optionStyle->visibility() == Visibility::Visible));
        CHECK(itemStyle.textDirection() == optionStyle->writingMode().bidiDirection());
        CHECK(DOMLayerRegistry::render().formControlTheme().popsMenuByArrowKeys() == RenderTheme::singleton().popsMenuByArrowKeys());
        CHECK(DOMLayerRegistry::render().formControlTheme().popsMenuBySpaceOrReturn() == RenderTheme::singleton().popsMenuBySpaceOrReturn());
    }

    // The custom style of the select's fallback button (table entry; StyleTreeResolver resolves it through the kind table).
    {
        auto fallbackButton = [&](const char* id) -> Element& {
            auto& select = downcast<HTMLSelectElement>(element(id));
            RefPtr root = select.userAgentShadowRoot();
            CHECK(root);
            RefPtr slot = root->firstChild();
            CHECK(slot);
            auto* button = dynamicDowncast<Element>(slot->firstChild());
            CHECK(button);
            return *button;
        };
        for (const char* id : { "menu", "endsel", "rtlsel" }) {
            auto& button = fallbackButton(id);
            CHECK(button.customStyleKind() == CustomStyleKind::SelectFallbackButtonElement);
            CHECK(button.hasCustomStyleResolveCallbacks());
            CHECK(button.renderer());
        }
        // text-align start/end become left/right by the host direction (the body of the custom style); the host keeps start/end.
        CHECK(fallbackButton("menu").renderer()->style().textAlign() == Style::TextAlign::Left);
        CHECK(element("menu").renderer()->style().textAlign() == Style::TextAlign::Start);
        CHECK(fallbackButton("endsel").renderer()->style().textAlign() == Style::TextAlign::Right);
        CHECK(fallbackButton("rtlsel").renderer()->style().textAlign() == Style::TextAlign::Right);
        CHECK(Style::customStyleResolver(CustomStyleKind::SelectFallbackButtonElement));
        CHECK(!Style::customStyleResolver(CustomStyleKind::None));
        CHECK(element("det").customStyleKind() == CustomStyleKind::None);
    }

    // RenderProgress::elementStateDidChange(ProgressValue): changing the value moves the renderer's position.
    {
        auto& progress = element("pr");
        auto& renderProgress = downcast<RenderProgress>(*progress.renderer());
        CHECK(renderProgress.position() > 0.29 && renderProgress.position() < 0.31);
        progress.setAttributeWithoutSynchronization(HTMLNames::valueAttr, "7"_s);
        CHECK(renderProgress.position() > 0.69 && renderProgress.position() < 0.71);
        progress.setAttributeWithoutSynchronization(HTMLNames::valueAttr, "10"_s);
        CHECK(renderProgress.position() > 0.99);
    }

    // OptionsChanged and UpdateFromElement reach RenderMenuList: a wider option list widens the control.
    {
        auto& menu = downcast<HTMLSelectElement>(element("menu"));
        int narrow = menu.offsetWidth();
        CHECK(narrow > 0);
        CHECK(!menu.setInnerHTML("<option>a</option><option selected>bb</option><option>cccccccccccccccccccccccccccccccccccccccccccccccc</option>"_s).hasException());
        page->layout();
        CHECK(menu.offsetWidth() > narrow);
        CHECK(is<RenderMenuList>(menu.renderer()));
        // The same control after the options are replaced by the short list gets narrower again.
        int wide = menu.offsetWidth();
        CHECK(!menu.setInnerHTML("<option>a</option>"_s).hasException());
        page->layout();
        CHECK(menu.offsetWidth() < wide);
    }
    // List box: SelectionChanged reaches RenderListBox::selectionChanged() (the selection is scrolled into view) and OptionsChanged
    // reaches setOptionsChanged() so the following UpdateFromElement re-measures the items (a wider option widens the shrink-to-fit box).
    {
        auto& list = downcast<HTMLSelectElement>(element("list"));
        auto& renderListBox = downcast<RenderListBox>(*list.renderer());
        auto scrollTop = [&] { return static_cast<RenderBox&>(renderListBox).scrollTop(); };
        list.setSelectedIndex(0);
        page->layout();
        CHECK(scrollTop() == 0);
        list.setSelectedIndex(4);
        page->layout();
        CHECK(scrollTop() > 0);
        list.setSelectedIndex(0);
        page->layout();
        CHECK(scrollTop() == 0);
        int narrow = list.offsetWidth();
        CHECK(narrow > 0);
        CHECK(!list.setInnerHTML("<option>a</option><option>b</option><option>cccccccccccccccccccccccccccccccccccccccccccccccc</option><option>d</option><option>e</option>"_s).hasException());
        page->layout();
        CHECK(is<RenderListBox>(list.renderer()));
        CHECK(list.offsetWidth() > narrow);
    }

    // UpdateFromElement reaches every renderer class, not only the form-control classes that override elementStateDidChange(). The
    // search field's cancel button takes its visibility from the value in two places: its custom style (resolved when the button is
    // restyled) and RenderSearchField::updateFromElement() (which restyles the button in place). The button's style is made stale by
    // hand (hidden although the value is not empty); then the paths that used to call renderer->updateFromElement() directly must
    // bring it back: the notification sent through the renderer handle, and the post-resolution callback of
    // HTMLFormControlElement::didRecalcStyle after a style change on the host. Without the base RenderObject mapping of
    // UpdateFromElement neither does anything for a RenderSearchField.
    {
        auto cancelRenderer = [&](Element& input) -> RenderElement& {
            auto* renderSearchField = dynamicDowncast<RenderSearchField>(input.renderer());
            CHECK(renderSearchField);
            auto* cancel = downcast<HTMLInputElement>(input).cancelButtonElement();
            CHECK(cancel && cancel->renderer());
            return *cancel->renderer();
        };
        auto setCancelVisibility = [&](Element& input, Visibility visibility) {
            auto& renderer = cancelRenderer(input);
            auto style = Style::ComputedStyle::clone(renderer.style());
            style.setVisibility(visibility);
            renderer.setStyle(WTF::move(style));
        };
        CHECK(cancelRenderer(element("srchEmpty")).style().usedVisibility() == Visibility::Hidden);
        CHECK(cancelRenderer(element("srchFull")).style().usedVisibility() == Visibility::Visible);
        // The notification through the handle.
        auto& full = element("srchFull");
        setCancelVisibility(full, Visibility::Hidden);
        CHECK(cancelRenderer(full).style().usedVisibility() == Visibility::Hidden);
        CHECK(full.rendererHandle());
        full.rendererHandle()->elementStateDidChange(ElementRendererUpdate::UpdateFromElement);
        CHECK(cancelRenderer(full).style().usedVisibility() == Visibility::Visible);
        // After a style recalculation of the host (a non-inherited property, so the button itself is not restyled).
        setCancelVisibility(full, Visibility::Hidden);
        full.setAttributeWithoutSynchronization(HTMLNames::styleAttr, "outline: 1px solid red"_s);
        page->layout();
        CHECK(cancelRenderer(full).style().usedVisibility() == Visibility::Visible);
        // The file upload control gets the same notification (its updateFromElement() only has effects on the drop-target state and a
        // repaint, which no plumbing observer sees; the renderer class is checked so the notification has a receiver to reach).
        CHECK(element("upload").renderer() && element("upload").renderer()->isRenderFileUploadControl());
    }
    std::puts("G3 H2 plumbing PASS: form-control factory cases, list box and menu list operations, theme, fallback button style, renderer notifications");
}

// G3 ED (decision O3 (b)): the DOM half of the editing model reaches the line-box half through DOMRenderLayer::editingLayout(). Every
// check compares what the DOM half answers with the answer of the render-side function it replaced, on a document whose layout
// makes the answer differ from "no layout" (so a registry that serves the null layer, or a switch that is not wired, fails).
static void checkEditingLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-editing";
    auto page = engine.createPage("g3-editing", 400, 400);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><body style="margin:0">
        <p id="p1" style="margin:0">Hello  world again</p>
        <p id="p2" style="margin:0">second<br>third</p>
        <div id="d1" contenteditable="true">edit <b id="bold">me</b> now</div>
        <span id="emoji">&#x1F600;a</span>
        <ul><li id="li">item</li></ul>
        <table id="tbl"><tr><td id="cell">c</td><td>d</td></tr></table>
        <hr id="hr"><img id="img" width="4" height="4">
        <span id="hidden" style="display:none">gone</span>
        <div id="ib" style="display:inline-block">x</div>)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto firstText = [&](Element& parent) -> Text& {
        auto* text = dynamicDowncast<Text>(parent.firstChild());
        CHECK(text);
        return *text;
    };
    auto& layout = DOMLayerRegistry::render().editingLayout();

    // The layer is the render layer's, not the null one (the next checks fail against the null layer too).
    CHECK(&layout != &nullEditingLayoutQueries());
    CHECK(layout.rendererKinds(element("li")).contains(EditingRendererKind::ListItem));

    // rendererKinds mirrors the renderer predicates the DOM half read before the split, for every node.
    unsigned nodesWithRenderer = 0;
    for (RefPtr<Node> node = document->documentElement(); node; node = NodeTraversal::next(*node)) {
        auto kinds = layout.rendererKinds(*node);
        CheckedPtr renderer = node->renderer();
        CHECK(kinds.contains(EditingRendererKind::HasRenderer) == !!renderer);
        if (!renderer) {
            CHECK(kinds.isEmpty());
            continue;
        }
        ++nodesWithRenderer;
        CHECK(kinds.contains(EditingRendererKind::Inline) == renderer->isInline());
        CHECK(kinds.contains(EditingRendererKind::Table) == renderer->isRenderTable());
        CHECK(kinds.contains(EditingRendererKind::TableCell) == renderer->isRenderTableCell());
        CHECK(kinds.contains(EditingRendererKind::TableRow) == renderer->isRenderTableRow());
        CHECK(kinds.contains(EditingRendererKind::TableSection) == renderer->isRenderTableSection());
        CHECK(kinds.contains(EditingRendererKind::TableColumn) == renderer->isRenderTableCol());
        CHECK(kinds.contains(EditingRendererKind::ListItem) == renderer->isRenderListItem());
        CHECK(kinds.contains(EditingRendererKind::BlockFlow) == renderer->isRenderBlockFlow());
        CHECK(kinds.contains(EditingRendererKind::Image) == renderer->isImage());
        CHECK(kinds.contains(EditingRendererKind::HorizontalRule) == renderer->isHR());
        CHECK(kinds.contains(EditingRendererKind::CanHaveChildren) == renderer->canHaveChildren());

        // The predicates of Editing.cpp that moved from the renderer to the kinds answer as their old bodies did.
        CHECK(isBlock(*node) == !renderer->isInline());
        CHECK(isInline(*node) == renderer->isInline());
        CHECK(isTableStructureNode(*node) == (renderer->isRenderTableCell() || renderer->isRenderTableRow() || renderer->isRenderTableSection() || renderer->isRenderTableCol()));
        CHECK(isListItem(*node) == (isListHTMLElement(node->parentNode()) || renderer->isRenderListItem()));
        CHECK(isTableCell(*node) == renderer->isRenderTableCell());
        CHECK(isRenderedAsNonInlineTableImageOrHR(node.get()) == (!renderer->isInline() && (renderer->isRenderTable() || renderer->isImage() || renderer->isHR())));
        if (is<HTMLElement>(*node))
            CHECK(isRenderedTable(node.get()) == renderer->isRenderTable());
    }
    CHECK(nodesWithRenderer > 10);
    CHECK(!element("hidden").renderer() && layout.rendererKinds(element("hidden")).isEmpty());
    CHECK(!isBlock(element("hidden")) && !isInline(element("hidden")) && !isRenderedTable(&element("hidden")));
    CHECK(isTableCell(element("cell")) && isTableStructureNode(element("cell")) && isRenderedTable(&element("tbl")));
    CHECK(isRenderedAsNonInlineTableImageOrHR(&element("hr")) && isRenderedAsNonInlineTableImageOrHR(&element("tbl")));
    CHECK(!isRenderedAsNonInlineTableImageOrHR(&element("p1")) && !isRenderedAsNonInlineTableImageOrHR(&element("hidden")) && !isRenderedAsNonInlineTableImageOrHR(nullptr));

    // Position's line-box readers: the operation is Position::upstream/downstream/isCandidate, and it is not the identity.
    auto& p1 = element("p1");
    auto& p1Text = firstText(p1);
    Position beforeText(&p1, 0, Position::PositionIsOffsetInAnchor);
    Position inText(&p1Text, 0);
    CHECK(layout.downstream(beforeText, CannotCrossEditingBoundary) == downstream(beforeText, CannotCrossEditingBoundary));
    CHECK(layout.downstream(beforeText, CannotCrossEditingBoundary) == inText);
    CHECK(layout.upstream(inText, CannotCrossEditingBoundary) == upstream(inText, CannotCrossEditingBoundary));
    CHECK(layout.isCandidate(inText, AllowUserSelectNone::No) && isCandidate(inText));
    CHECK(layout.isCandidate(beforeText, AllowUserSelectNone::No) == isCandidate(beforeText));
    for (const char* id : { "p1", "p2", "d1", "bold", "emoji", "li", "cell", "hr", "img", "ib" }) {
        auto& node = element(id);
        for (unsigned offset = 0; offset <= static_cast<unsigned>(lastOffsetForEditing(node)); ++offset) {
            Position position(&node, offset, Position::PositionIsOffsetInAnchor);
            for (auto rule : { CanCrossEditingBoundary, CannotCrossEditingBoundary }) {
                CHECK(layout.upstream(position, rule) == upstream(position, rule));
                CHECK(layout.downstream(position, rule) == downstream(position, rule));
            }
            CHECK(layout.isCandidate(position, AllowUserSelectNone::No) == isCandidate(position, AllowUserSelectNone::No));
            CHECK(layout.canonicalPosition(position, AllowUserSelectNone::No) == VisiblePosition(position).deepEquivalent());
        }
    }
    CHECK(layout.canonicalPosition(beforeText, AllowUserSelectNone::No) == inText);

    // Position::atEditingBoundary (a DOM-half function that reads upstream/downstream through the layer).
    for (const char* id : { "p1", "d1", "bold" }) {
        auto& node = element(id);
        for (unsigned offset = 0; offset <= static_cast<unsigned>(lastOffsetForEditing(node)); ++offset) {
            Position position(&node, offset, Position::PositionIsOffsetInAnchor);
            Position nextPosition = downstream(position, CanCrossEditingBoundary);
            Position prevPosition = upstream(position, CanCrossEditingBoundary);
            bool expected = (position.atFirstEditingPositionForNode() && nextPosition.isNotNull() && !nextPosition.deprecatedNode()->hasEditableStyle())
                || (position.atLastEditingPositionForNode() && prevPosition.isNotNull() && !prevPosition.deprecatedNode()->hasEditableStyle())
                || (nextPosition.isNotNull() && !nextPosition.deprecatedNode()->hasEditableStyle() && prevPosition.isNotNull() && !prevPosition.deprecatedNode()->hasEditableStyle());
            CHECK(position.atEditingBoundary() == expected);
        }
    }
    CHECK(Position(&p1, 0, Position::PositionIsOffsetInAnchor).atEditingBoundary());

    // VisibleSelection::validate goes through the layer: a caret and a range are canonicalised.
    VisibleSelection caret(beforeText);
    CHECK(caret.isCaret() && caret.start() == inText && caret.end() == inText);
    CHECK(caret.start() == VisiblePosition(beforeText).deepEquivalent());
    VisibleSelection range(Position(&p1Text, 1), Position(&firstText(element("p2")), 3));
    CHECK(range.isRange());
    CHECK(range.start() == downstream(VisiblePosition(Position(&p1Text, 1)).deepEquivalent()));
    CHECK(range.end() == upstream(VisiblePosition(Position(&firstText(element("p2")), 3)).deepEquivalent()));
    auto contents = VisibleSelection::selectionFromContentsOfNode(&element("p1"));
    CHECK(contents.isRange() && contents.start() == inText);
    CHECK(contents.toNormalizedRange() && contents.toNormalizedRange()->start.container.ptr() == &p1Text);

    // Range::expand reaches VisibleUnits through the layer.
    {
        auto expanding = document->createRange();
        CHECK(!expanding->setStart(Ref<Node> { p1Text }, 2).hasException() && !expanding->setEnd(Ref<Node> { p1Text }, 2).hasException());
        CHECK(!expanding->expand("word"_s).hasException());
        CHECK(expanding->startOffset() == 0 && expanding->endOffset() == 5);
        CHECK(!expanding->expand("nonsense"_s).hasException());
        CHECK(expanding->startOffset() == 0 && expanding->endOffset() == 5);
        auto block = document->createRange();
        CHECK(!block->setStart(Ref<Node> { p1Text }, 3).hasException() && !block->setEnd(Ref<Node> { p1Text }, 3).hasException());
        CHECK(!block->expand("block"_s).hasException());
        auto expectedStart = startOfParagraph(VisiblePosition(Position(&p1Text, 3))).deepEquivalent();
        auto expectedEnd = endOfParagraph(VisiblePosition(Position(&p1Text, 3))).deepEquivalent();
        CHECK(&block->startContainer() == expectedStart.containerNode() && static_cast<int>(block->startOffset()) == expectedStart.computeOffsetInContainerNode());
        CHECK(&block->endContainer() == expectedEnd.containerNode() && static_cast<int>(block->endOffset()) == expectedEnd.computeOffsetInContainerNode());
    }

    // TextIterator's rendered text: the layer returns the rendered text (a <br> is a newline; character data has none).
    auto body = document->bodyOrFrameset();
    CHECK(body);
    auto bodyRange = makeRangeSelectingNodeContents(*body);
    auto rendered = layout.plainText(bodyRange, { }, false);
    CHECK(rendered == plainText(bodyRange, { }, false));
    CHECK(rendered.contains("second\nthird"_s) && !body->textContent().contains("second\nthird"_s));
    CHECK(!rendered.contains("gone"_s));
    auto p2Range = makeRangeSelectingNodeContents(element("p2"));
    CHECK(layout.plainText(p2Range, { }, false) == "second\nthird"_s);
    CHECK(layout.characterCount(bodyRange, { }) == characterCount(bodyRange, { }) && layout.characterCount(p2Range, { }) == 12);
    CHECK(layout.characterCount(p2Range, TextIteratorBehavior::EmitsCharactersBetweenAllVisiblePositions) == characterCount(p2Range, TextIteratorBehavior::EmitsCharactersBetweenAllVisiblePositions));
    CHECK(layout.resolveCharacterLocation(bodyRange, 7, { }) == resolveCharacterLocation(bodyRange, 7, { }));
    CHECK(layout.characterRange(bodyRange.start, p2Range, { }) == characterRange(bodyRange.start, p2Range, { }));
    CHECK(layout.characterRange(bodyRange.start, p2Range, { }).length == 12);
    auto runs = layout.textRuns(bodyRange);
    size_t index = 0;
    for (TextIterator iterator(bodyRange); !iterator.atEnd(); iterator.advance(), ++index) {
        CHECK(index < runs.size());
        auto currentRange = iterator.range();
        CHECK(runs[index].node == currentRange.start.container.ptr() && runs[index].startOffset == currentRange.start.offset && runs[index].endOffset == currentRange.end.offset);
    }
    CHECK(index == runs.size() && index > 4);
    auto found = layout.findPlainText(bodyRange, "world"_s, FindOption::CaseInsensitive);
    CHECK(found == findPlainText(bodyRange, "world"_s, FindOption::CaseInsensitive));
    CHECK(!found.collapsed() && plainText(found) == "world"_s);
    CHECK(layout.containsPlainText("Hello World"_s, "world"_s, FindOption::CaseInsensitive) == containsPlainText("Hello World"_s, "world"_s, FindOption::CaseInsensitive));
    CHECK(layout.containsPlainText("Hello World"_s, "world"_s, FindOption::CaseInsensitive) && !layout.containsPlainText("Hello World"_s, "worlds"_s, FindOption::CaseInsensitive));

    // The caret's step through a text renderer (a surrogate pair is one step) and Position's unchecked offsets built on it.
    auto& emojiText = firstText(element("emoji"));
    CHECK(emojiText.renderer());
    CHECK(layout.previousOffset(emojiText, 2) == emojiText.renderer()->previousOffset(2) && layout.previousOffset(emojiText, 2) == 0);
    CHECK(layout.nextOffset(emojiText, 0) == emojiText.renderer()->nextOffset(0) && layout.nextOffset(emojiText, 0) == 2);
    CHECK(layout.previousOffsetForBackwardDeletion(emojiText, 2) == emojiText.renderer()->previousOffsetForBackwardDeletion(2));
    CHECK(Position::uncheckedPreviousOffset(&emojiText, 2) == 0 && Position::uncheckedNextOffset(&emojiText, 0) == 2);
    CHECK(layout.previousOffset(element("hidden"), 3) == 2 && layout.nextOffset(element("hidden"), 3) == 4);
    PositionIterator iterator(Position(&emojiText, 0));
    iterator.increment();
    CHECK(iterator.offsetInLeafNode() == 2);

    // Position::nodeIsUserSelectNone/All read the used user-select through the style facts.
    CHECK(!Position::nodeIsUserSelectNone(&p1) && !Position::nodeIsUserSelectAll(&p1) && !Position::nodeIsUserSelectNone(nullptr));
    CHECK(!Position::nodeIsUserSelectNone(&element("hidden")));
    // The editing layer of a document without layout (nullEditingLayoutQueries(), what the registry answers with no render
    // layer): the answers of a document without renderers before the split.
    {
        auto& none = nullEditingLayoutQueries();
        CHECK(&none != &layout);
        // Nothing is a candidate, so the canonical position of anything is null (VisiblePosition's constructor computed
        // it this way), and the null layer agrees with itself: no canonical position that is not a candidate.
        CHECK(none.canonicalPosition(inText, AllowUserSelectNone::No).isNull());
        CHECK(none.canonicalPosition(beforeText, AllowUserSelectNone::No).isNull());
        CHECK(!none.isCandidate(inText, AllowUserSelectNone::No) && !none.isCandidate(beforeText, AllowUserSelectNone::No));
        // Range::expand: a known unit expands to null endpoints, which Range::expand reports as the TypeError it threw
        // without renderers (VisiblePosition null: no container); an unknown unit leaves the range alone.
        for (auto unit : { "word"_s, "sentence"_s, "block"_s, "document"_s }) {
            auto expanded = none.expandedRangeEndpoints(inText, inText, unit);
            CHECK(expanded && expanded->first.isNull() && expanded->second.isNull());
        }
        CHECK(!none.expandedRangeEndpoints(inText, inText, "nonsense"_s));

        // characterRange agrees with characterCount (and with the plain text), all over the character data: the
        // expectation is summed independently from the Text nodes of the body in tree order.
        auto& p2Text = firstText(element("p2"));
        uint64_t totalLength = 0;
        uint64_t beforeP2 = 0;
        bool seenP2 = false;
        for (RefPtr<Node> node = body; node; node = NodeTraversal::next(*node, body)) {
            auto* text = dynamicDowncast<Text>(node.get());
            if (!text)
                continue;
            if (text == &p2Text)
                seenP2 = true;
            totalLength += text->length();
            if (!seenP2)
                beforeP2 += text->length();
        }
        CHECK(seenP2 && beforeP2 > 0 && totalLength > beforeP2 + 11);
        CHECK(none.characterCount(p2Range, { }) == 11);
        CHECK(none.characterCount(bodyRange, { }) == totalLength);
        CHECK(none.plainText(p2Range, { }, false) == "secondthird"_s && none.plainText(p2Range, { }, false).length() == none.characterCount(p2Range, { }));
        auto characters = none.characterRange(bodyRange.start, p2Range, { });
        CHECK(characters.location == beforeP2 && characters.length == 11);
        CHECK(characters.length == none.characterCount(p2Range, { }));
        CHECK(characters.location == none.characterCount({ bodyRange.start, p2Range.start }, { }));
        CHECK((none.characterRange(bodyRange.start, bodyRange, { }) == CharacterRange { 0, totalLength }));
        // A reversed range counts like its ordered one; an empty one has no characters.
        CHECK(none.characterCount({ p2Range.end, p2Range.start }, { }) == 11);
        CHECK(!none.characterCount({ p2Range.start, p2Range.start }, { }));
        // resolveCharacterLocation inverts it.
        CHECK(none.resolveCharacterLocation(bodyRange, 0, { }) == bodyRange.start);
        for (uint64_t location : { uint64_t { 1 }, beforeP2, beforeP2 + 6, beforeP2 + 11, totalLength - 1, totalLength })
            CHECK(none.characterCount({ bodyRange.start, none.resolveCharacterLocation(bodyRange, location, { }) }, { }) == location);
        CHECK(none.resolveCharacterLocation(bodyRange, totalLength + 5, { }) == bodyRange.end);
        // Display:none text is character data too (rendered text has none of it).
        auto hiddenRange = makeRangeSelectingNodeContents(element("hidden"));
        CHECK(none.characterCount(hiddenRange, { }) == 4 && layout.characterCount(hiddenRange, { }) == 0);
    }
    // The caller handoffs: every DOM-half caller of the layer, with an observable result whose expectation comes from the
    // document and not from the layer.
    {
        auto& d1 = element("d1");
        auto& d1Text = firstText(d1);
        auto& boldText = firstText(element("bold"));

        // Element::updateFocusAppearance: the caret of a root editable element is the canonical position of its first position
        // (the first position is before the text; the caret sits in it).
        CHECK(document->editing().selection().isNone());
        CHECK(firstPositionInOrBeforeNode(&d1) != Position(&d1Text, 0));
        d1.updateFocusAppearance(SelectionRestorationMode::PlaceCaretAtStart, SelectionRevealMode::DoNotReveal);
        {
            auto& selection = document->editing().selection();
            CHECK(selection.isCaret() && selection.rootEditableElement() == &d1);
            CHECK(selection.start().containerNode() == &d1Text && selection.start().computeOffsetInContainerNode() == 0);
        }

        // Document::updateHighlightPositions: a highlight range gets the canonical positions of its endpoints (null before).
        auto& highlights = document->fragmentHighlightRegistry();
        highlights.addAnnotationHighlightWithRange(StaticRange::create(SimpleRange { { p1Text, 1 }, { p1Text, 4 } }));
        RefPtr<HighlightRange> highlightRange;
        for (auto& highlight : highlights.map()) {
            for (auto& candidate : highlight.value->highlightRanges())
                highlightRange = candidate.ptr();
        }
        CHECK(highlightRange && highlightRange->startPosition().isNull() && highlightRange->endPosition().isNull());
        document->updateHighlightPositions();
        CHECK(highlightRange->startPosition().containerNode() == &p1Text && highlightRange->startPosition().computeOffsetInContainerNode() == 1);
        CHECK(highlightRange->endPosition().containerNode() == &p1Text && highlightRange->endPosition().computeOffsetInContainerNode() == 4);

        // ImageOverlay::characterRange: the selection's characters counted from the start of the overlay, as rendered
        // (the two collapsed spaces are one character): "alpha beta " is 11 characters before "gamma".
        {
            Ref host = HTMLDivElement::create(*document);
            Ref overlay = HTMLDivElement::create(*document);
            overlay->setIdAttribute("image-overlay"_s);
            Ref overlayText = document->createTextNode("alpha  beta gamma"_s);
            CHECK(!overlay->appendChild(overlayText).hasException());
            CHECK(!host->ensureUserAgentShadowRoot().appendChild(overlay).hasException());
            CHECK(!document->bodyOrFrameset()->appendChild(host).hasException());
            page->layout();
            CHECK(ImageOverlay::hasOverlay(host));
            VisibleSelection inOverlay(Position(overlayText.ptr(), 12), Position(overlayText.ptr(), 17));
            CHECK(inOverlay.isRange());
            auto characters = ImageOverlay::characterRange(inOverlay);
            CHECK(characters);
            CHECK((*characters == CharacterRange { 11, 5 }));
            CHECK(!ImageOverlay::characterRange(VisibleSelection(Position(&p1Text, 1), Position(&p1Text, 4))));
        }

        // DocumentMarkerController: a marker over a range lands on the rendered text runs only ("second", <br>, "third"; not the
        // display:none text).
        {
            auto& p2Text1 = firstText(element("p2"));
            auto* p2Text2 = dynamicDowncast<Text>(p2Text1.nextSibling() ? p2Text1.nextSibling()->nextSibling() : nullptr);
            CHECK(p2Text2);
            auto& hiddenText = firstText(element("hidden"));
            CHECK(document->markers().addMarker(makeRangeSelectingNodeContents(*document->bodyOrFrameset()), DocumentMarkerType::TextMatch));
            auto first = document->markers().markersFor(p2Text1);
            auto second = document->markers().markersFor(*p2Text2);
            CHECK(first.size() == 1 && first[0]->startOffset() == 0 && first[0]->endOffset() == 6);
            CHECK(second.size() == 1 && second[0]->startOffset() == 0 && second[0]->endOffset() == 5);
            CHECK(document->markers().markersFor(hiddenText).isEmpty());
            document->markers().removeMarkers(DocumentMarkerType::TextMatch);
        }

        // FragmentDirectiveRangeFinder: the text directive finds "world" in the rendered text, where the collapsed double space
        // sits in front of it, and not "gone" (display:none).
        {
            auto found = FragmentDirectiveRangeFinder::findRangeFromTextDirective({ { }, "world"_s, { }, { } }, *document);
            CHECK(found && found->start.container.ptr() == &p1Text && found->start.offset == 7 && found->end.container.ptr() == &p1Text && found->end.offset == 12);
            CHECK(!FragmentDirectiveRangeFinder::findRangeFromTextDirective({ { }, "gone"_s, { }, { } }, *document));
            // Rendered text collapses the double space: "Hello world" is found (data has two spaces, so only the layer finds it).
            auto collapsed = FragmentDirectiveRangeFinder::findRangeFromTextDirective({ { }, "Hello world"_s, { }, { } }, *document);
            CHECK(collapsed && collapsed->start.container.ptr() == &p1Text && collapsed->start.offset == 0 && collapsed->end.container.ptr() == &p1Text && collapsed->end.offset == 12);
        }

        // HTMLTextAreaElement maxlength: the inserted text is truncated by what the selection replaces, which is counted in rendered
        // characters ("cdef" of "abcdefgh" is selected: room for 10 - (8 - 4) = 6 characters).
        {
            auto created = document->createElementForBindings("textarea"_s);
            CHECK(!created.hasException());
            Ref<Element> textareaElement = created.releaseReturnValue();
            auto* textarea = dynamicDowncast<HTMLTextAreaElement>(textareaElement.ptr());
            CHECK(textarea);
            textarea->setAttributeWithoutSynchronization(HTMLNames::maxlengthAttr, "10"_s);
            textarea->setValue("abcdefgh"_s);
            CHECK(!document->bodyOrFrameset()->appendChild(*textarea).hasException());
            page->layout();
            document->setFocusedElement(textarea);
            textarea->setSelectionRange(2, 6);
            CHECK(document->editing().selection().toNormalizedRange());
            auto event = BeforeTextInsertedEvent::create("XXXXXXXX"_s);
            textarea->dispatchEvent(event);
            CHECK(event->text() == "XXXXXX"_s);
            // Without a selection nothing is replaced: room for 2.
            document->setFocusedElement(nullptr);
            auto second = BeforeTextInsertedEvent::create("XXXXXXXX"_s);
            textarea->dispatchEvent(second);
            CHECK(second->text() == "XX"_s);
        }

        // EditingStyle::styleAtSelectionStart: the style where the selection starts (bold in <b>, not bold after it), and for a
        // range that starts at the end of a text node, the style of the text it continues into.
        auto& bold = element("bold");
        auto& nowText = *dynamicDowncast<Text>(bold.nextSibling());
        auto& editText = firstText(d1);
        {
            auto inBold = EditingStyle::styleAtSelectionStart(VisibleSelection(Position(&boldText, 1)));
            CHECK(inBold && inBold->hasStyle(CSSPropertyFontWeight, "bold"_s));
            auto afterBold = EditingStyle::styleAtSelectionStart(VisibleSelection(Position(&nowText, 2)));
            CHECK(afterBold && !afterBold->hasStyle(CSSPropertyFontWeight, "bold"_s));
            auto endOfPlain = EditingStyle::styleAtSelectionStart(VisibleSelection(Position(&editText, editText.length()), Position(&nowText, 2)));
            CHECK(endOfPlain && endOfPlain->hasStyle(CSSPropertyFontWeight, "bold"_s));
            // The two position operations behind it, against the free functions they forward to.
            VisibleSelection continued(Position(&editText, editText.length()), Position(&nowText, 2));
            CHECK(layout.adjustedSelectionStartForStyleComputation(continued) == adjustedSelectionStartForStyleComputation(continued));
            CHECK(layout.nextVisuallyDistinctCandidate(Position(&editText, editText.length())) == nextVisuallyDistinctCandidate(Position(&editText, editText.length())));
            CHECK(layout.nextVisuallyDistinctCandidate(Position(&editText, editText.length())).containerNode() == &boldText);
        }

        // A range that starts at the end of a paragraph takes the style of the next one (p2 is bold for this check only).
        {
            auto& p2 = element("p2");
            auto& p2First = firstText(p2);
            p2.setAttributeWithoutSynchronization(HTMLNames::styleAttr, "font-weight: bold"_s);
            page->layout();
            VisibleSelection acrossParagraphs(Position(&p1Text, p1Text.length()), Position(&p2First, 3));
            CHECK(acrossParagraphs.isRange() && acrossParagraphs.start().containerNode() == &p1Text);
            auto adjusted = layout.adjustedSelectionStartForStyleComputation(acrossParagraphs);
            CHECK(adjusted.containerNode() == &p2First && adjusted.computeOffsetInContainerNode() == 0);
            auto next = layout.nextVisuallyDistinctCandidate(Position(&p1Text, p1Text.length()));
            CHECK(next.containerNode() == &p2First && next.computeOffsetInContainerNode() == 0);
            auto style = EditingStyle::styleAtSelectionStart(acrossParagraphs);
            CHECK(style && style->hasStyle(CSSPropertyFontWeight, "bold"_s));
            auto before = EditingStyle::styleAtSelectionStart(VisibleSelection(Position(&p1Text, 2)));
            CHECK(before && !before->hasStyle(CSSPropertyFontWeight, "bold"_s));
            p2.removeAttribute(HTMLNames::styleAttr);
            page->layout();
        }

        // EditingStyle::textDirectionForSelection: a caret in an embedded run takes its direction; a caret elsewhere is natural.
        {
            bold.setAttributeWithoutSynchronization(HTMLNames::dirAttr, "rtl"_s);
            page->layout();
            bool nested = true;
            CHECK(EditingStyle::textDirectionForSelection(VisibleSelection(Position(&boldText, 1)), nullptr, nested) == WritingDirection::RightToLeft);
            CHECK(!nested);
            nested = true;
            CHECK(EditingStyle::textDirectionForSelection(VisibleSelection(Position(&nowText, 2)), nullptr, nested) == WritingDirection::Natural);
            CHECK(!nested);
            // A range inside the embedding takes its direction; one that leaves it (its end outside) does not.
            nested = true;
            CHECK(EditingStyle::textDirectionForSelection(VisibleSelection(Position(&boldText, 0), Position(&boldText, 2)), nullptr, nested) == WritingDirection::RightToLeft);
            CHECK(!nested);
            nested = true;
            CHECK(EditingStyle::textDirectionForSelection(VisibleSelection(Position(&boldText, 0), Position(&nowText, 2)), nullptr, nested) == WritingDirection::Natural);
            nested = false;
            CHECK(EditingStyle::textDirectionForSelection(VisibleSelection { }, nullptr, nested) == WritingDirection::Natural);
            CHECK(nested);
            bold.removeAttribute(HTMLNames::dirAttr);
            page->layout();
        }

        // HTMLTextFormControlElement: index and VisiblePosition convert into each other (a text control moved above render).
        {
            auto inputCreated = document->createElementForBindings("input"_s);
            CHECK(!inputCreated.hasException());
            Ref<Element> inputElement = inputCreated.releaseReturnValue();
            auto* input = dynamicDowncast<HTMLInputElement>(inputElement.ptr());
            CHECK(input);
            input->setValue("hello"_s);
            CHECK(!document->bodyOrFrameset()->appendChild(*input).hasException());
            page->layout();
            for (int index = 0; index <= 5; ++index) {
                auto position = textControlVisiblePositionForIndex(*input, index);
                CHECK(position.isNotNull());
                CHECK(textControlIndexForVisiblePosition(*input, position) == index);
            }
            CHECK(textControlIndexForVisiblePosition(*input, VisiblePosition(Position(&p1Text, 1))) == 0);
        }
    }
    std::puts("G3 ED plumbing PASS: renderer kinds, position readers, selection validation, range expansion, rendered text, caret offsets, no-layout contract, caller handoffs");
}

// G2 L (decision O2): the CachedResource family reaches the loading runtime only through the resload-owned interfaces:
// ResourceLoadDriver (frame/back-forward-cache/security-state checks, cache policy, extra request fields, loader
// strategy, image-load decision, document scope token and settings), ResourceLoadHandle (the loader that serves a
// resource), RequestOrigin (the origin a resource was requested from) and SVGImageCacheHandle (the SVG image cache).
// A recording driver and a recording handle drive CachedResource, CachedImage and CachedFont without any frame, so each
// assertion fails when the corresponding switch is broken: the order of the driver calls, the request the strategy
// receives, the state a denied or failed load leaves, the handle operations the family performs, and the real loader's
// answers (scope identity, settings, cache policy, image-load decision, request origin, SVG image sizes).
namespace {

struct RecordingLoadHandle final : public WebCore::ResourceLoadHandle, public WTF::RefCounted<RecordingLoadHandle> {
    void ref() const final { WTF::RefCounted<RecordingLoadHandle>::ref(); }
    void deref() const final { WTF::RefCounted<RecordingLoadHandle>::deref(); }
    std::optional<WebCore::ResourceLoaderIdentifier> loadIdentifier() const final { return std::nullopt; }
    void cancelLoad() final { ++cancelCount; }
    void cancelLoadIfNotFinishing() final { ++cancelIfNotFinishingCount; }
    bool loadReachedTerminalState() const final { return terminal; }
    void setLoadDataBufferingPolicy(WebCore::DataBufferingPolicy) final { }
    void setLoadDefersLoading(bool) final { }
    void clearLoadedData() final { }
#if USE(QUICK_LOOK)
    bool loadIsQuickLookResource() const final { return false; }
#endif
    std::optional<bool> shouldPaintBrokenImageForLoad(const URL&) const final { ++brokenImageQueries; return shouldPaintBrokenImage; }
    std::optional<WebCore::DownloadableBinaryFontTrustedTypes> downloadableBinaryFontTrustedTypesForLoad() const final { return trustedTypes; }
    bool loadIsDetachedOrStopping() const final { return detachedOrStopping; }

    bool terminal { false };
    bool detachedOrStopping { false };
    std::optional<bool> shouldPaintBrokenImage;
    std::optional<WebCore::DownloadableBinaryFontTrustedTypes> trustedTypes;
    mutable unsigned brokenImageQueries { 0 };
    unsigned cancelCount { 0 };
    unsigned cancelIfNotFinishingCount { 0 };
};

struct RecordingLoadDriver final : public WebCore::ResourceLoadDriver {
    bool mayStartLoad(const WebCore::CachedResource& resource, bool beaconOrPing, bool securityCheck) final
    {
        calls.push_back("mayStartLoad");
        lastBeaconOrPing = beaconOrPing;
        lastSecurityCheck = securityCheck;
        lastResource = &resource;
        return allow;
    }
    WebCore::CachePolicy cachePolicy(WebCore::CachedResourceType, const URL&) const final { calls.push_back("cachePolicy"); return policy; }
    void addExtraRequestFields(WebCore::ResourceRequest& request) final
    {
        calls.push_back("addExtraRequestFields");
        extraFieldsRequestHadFragment = !request.url().fragmentIdentifier().isNull();
        request.setHTTPHeaderField("X-Recording-Driver"_s, "yes"_s);
    }
    WebCore::KeepaliveRequestTracker& keepaliveRequestTracker() final { calls.push_back("keepaliveRequestTracker"); return tracker.get(); }
    bool usePingLoad() const final { calls.push_back("usePingLoad"); return false; }
    void startPingLoad(WebCore::ResourceRequest&, const WebCore::HTTPHeaderMap&, const WebCore::ResourceLoaderOptions&, WebCore::ContentSecurityPolicyImposition, WTF::Function<void(const WebCore::ResourceError&, const WebCore::ResourceResponse&)>&&) final { calls.push_back("startPingLoad"); }
    void startResourceLoad(WebCore::CachedResource&, WebCore::ResourceRequest&& request, const WebCore::ResourceLoaderOptions& options, WTF::CompletionHandler<void(RefPtr<WebCore::ResourceLoadHandle>&&)>&& completion) final
    {
        calls.push_back("startResourceLoad");
        started = true;
        startedRequest = WTF::move(request);
        startedOptions = options;
        completion(RefPtr<WebCore::ResourceLoadHandle> { handle });
    }
    bool shouldPerformImageLoad(const URL&) const final { calls.push_back("shouldPerformImageLoad"); return performImageLoad; }
    RefPtr<WebCore::ResourceLoadScope> loadScope() const final { calls.push_back("loadScope"); return scope; }
    RefPtr<const WebCore::ResourceSettingsHandle> settingsHandle() const final { calls.push_back("settingsHandle"); return settingsValue; }

    std::string callTrace() const
    {
        std::string trace;
        for (auto& call : calls)
            trace += (trace.empty() ? "" : ",") + call;
        return trace;
    }

    mutable std::vector<std::string> calls;
    bool allow { true };
    WebCore::CachePolicy policy { WebCore::CachePolicy::Verify };
    bool performImageLoad { true };
    bool lastBeaconOrPing { false };
    bool lastSecurityCheck { false };
    bool extraFieldsRequestHadFragment { false };
    bool started { false };
    const WebCore::CachedResource* lastResource { nullptr };
    WebCore::ResourceRequest startedRequest;
    WebCore::ResourceLoaderOptions startedOptions;
    RefPtr<RecordingLoadHandle> handle;
    RefPtr<WebCore::ResourceLoadScope> scope;
    RefPtr<const WebCore::ResourceSettingsHandle> settingsValue;
    WTF::Ref<WebCore::KeepaliveRequestTracker> tracker { WebCore::KeepaliveRequestTracker::create() };
};

// Reads what a loader reports about the frame while its document loader is stopping: the client of a resource that
// DocumentLoader::stopLoading() cancels is notified inside the stop (PR #58 L5).
class StopObserver final : public WebCore::CachedImageClient {
public:
    // Stack object that outlives its registration with the resource: no reference counting.
    void ref() const final { }
    void deref() const final { }
    void notifyFinished(WebCore::CachedResource&, const WebCore::NetworkLoadMetrics&, WebCore::LoadWillContinueInAnotherProcess) final
    {
        ++notified;
        if (!loader)
            return;
        state = loader->loadStartState();
        WebCore::ResourceLoadDriver& driver = *loader;
        refusedWithSecurityCheck = !driver.mayStartLoad(*probe, false, true);
        allowedWithoutSecurityCheck = driver.mayStartLoad(*probe, false, false);
        allowedForBeacon = driver.mayStartLoad(*probe, true, true);
    }
    WebCore::CachedResourceLoader* loader { nullptr };
    WebCore::CachedResource* probe { nullptr };
    std::optional<WebCore::CachedResourceLoader::LoadStartState> state;
    unsigned notified { 0 };
    bool refusedWithSecurityCheck { false };
    bool allowedWithoutSecurityCheck { false };
    bool allowedForBeacon { false };
};

}

static void checkResourceLoadDriver(Margen::Engine& engine)
{
    using namespace WebCore;
    auto page = engine.createPage("g2-l-resload", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><body style="margin:0"><img id="svg" src="data:image/svg+xml;utf8,%3Csvg xmlns='http://www.w3.org/2000/svg' width='40' height='20'%3E%3Crect width='40' height='20'/%3E%3C/svg%3E"><img id="gif" src="data:image/gif;base64,R0lGODlhAQABAAAAACH5BAEKAAEALAAAAAABAAEAAAICTAEAOw=="></body>)HTML", "http://app.test/g2-l-resload"));
    page->layout();
    RefPtr<Document> document = findDocumentByURL("http://app.test/g2-l-resload");
    CHECK(document);
    auto& realLoader = document->cachedResourceLoader();
    ResourceLoadDriver& realDriver = realLoader;
    auto sessionID = PAL::SessionID::defaultSessionID();
    auto makeRequest = [&](const char* url, std::optional<ResourceLoaderOptions> options = std::nullopt) {
        CachedResourceRequest request { ResourceRequest { URL { String::fromUTF8(url) } }, options ? *options : CachedResourceLoader::defaultCachedResourceOptions() };
        request.setOrigin(document->securityOrigin());
        return request;
    };

    // CachedResource::load: the driver's checks come first and a refusal fails the resource before anything is started.
    {
        RecordingLoadDriver driver;
        driver.allow = false;
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/denied.png"), sessionID, nullptr));
        image->load(driver);
        CHECK(driver.callTrace() == "loadScope,settingsHandle,shouldPerformImageLoad,mayStartLoad");
        CHECK(driver.lastResource == image.ptr());
        CHECK(!driver.lastBeaconOrPing && driver.lastSecurityCheck);
        CHECK(!driver.started && !image->loader());
        CHECK(image->errorOccurred() && image->status() == CachedResource::LoadError && !image->isLoading());
    }
    // A refused image load decision loads nothing and the resource stays unloaded.
    {
        RecordingLoadDriver driver;
        driver.performImageLoad = false;
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/deferred.png"), sessionID, nullptr));
        image->load(driver);
        CHECK(driver.callTrace() == "loadScope,settingsHandle,shouldPerformImageLoad");
        CHECK(!image->isLoading() && !image->errorOccurred());
    }
    // An allowed load: the extra fields are added to the request without its fragment, the strategy receives the request with the
    // fragment, the priority and the options, and the loader it hands back becomes the resource's loader.
    {
        RecordingLoadDriver driver;
        driver.handle = adoptRef(*new RecordingLoadHandle);
        driver.scope = ResourceLoadScope::create();
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/allowed.png#fragment"), sessionID, nullptr));
        image->load(driver);
        CHECK(driver.callTrace() == "loadScope,settingsHandle,shouldPerformImageLoad,mayStartLoad,addExtraRequestFields,startResourceLoad");
        CHECK(driver.started && !driver.extraFieldsRequestHadFragment);
        CHECK(driver.startedRequest.url().string() == "http://app.test/allowed.png#fragment"_s);
        CHECK(driver.startedRequest.httpHeaderField("X-Recording-Driver"_s) == "yes"_s);
        CHECK(driver.startedRequest.priority() == image->loadPriority());
        CHECK(driver.startedOptions.mode == image->options().mode && driver.startedOptions.credentials == image->options().credentials);
        CHECK(image->loader() == static_cast<ResourceLoadHandle*>(driver.handle.get()));
        CHECK(image->status() == CachedResource::Pending && image->isLoading());
        // The scope token decides whether a later request may skip revalidation (same scope only).
        auto sameScope = makeRequest("http://app.test/allowed.png");
        CHECK(image->canSkipRevalidation(driver, sameScope));
        driver.scope = ResourceLoadScope::create();
        CHECK(!image->canSkipRevalidation(driver, sameScope));
        driver.scope = nullptr;
        CHECK(!image->canSkipRevalidation(driver, sameScope));
        // The loader handle answers the frame questions the image and the font ask: the broken image icon, termination, cancelling.
        auto handle = driver.handle;
        handle->shouldPaintBrokenImage = false;
        static_cast<CachedResource&>(image.get()).error(CachedResource::LoadError);
        CHECK(handle->brokenImageQueries == 1);
        CHECK(image->imageForRenderer(nullptr) == &Image::nullImage());
    }
    for (bool answer : { true, false }) {
        RecordingLoadDriver driver;
        driver.handle = adoptRef(*new RecordingLoadHandle);
        driver.handle->shouldPaintBrokenImage = answer;
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/broken.png"), sessionID, nullptr));
        image->load(driver);
        static_cast<CachedResource&>(image.get()).error(CachedResource::LoadError);
        CHECK(driver.handle->brokenImageQueries == 1);
        CHECK((image->imageForRenderer(nullptr) != &Image::nullImage()) == answer);
    }
    {
        // A loader without a frame answers nothing, so the default (paint the broken image icon) stays; a loader that reached its
        // terminal state is not asked at all.
        RecordingLoadDriver driver;
        driver.handle = adoptRef(*new RecordingLoadHandle);
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/noframe.png"), sessionID, nullptr));
        image->load(driver);
        static_cast<CachedResource&>(image.get()).error(CachedResource::LoadError);
        CHECK(driver.handle->brokenImageQueries == 1 && image->imageForRenderer(nullptr) != &Image::nullImage());
        RecordingLoadDriver terminalDriver;
        terminalDriver.handle = adoptRef(*new RecordingLoadHandle);
        terminalDriver.handle->terminal = true;
        terminalDriver.handle->shouldPaintBrokenImage = false;
        Ref terminalImage = adoptRef(*new CachedImage(makeRequest("http://app.test/terminal.png"), sessionID, nullptr));
        terminalImage->load(terminalDriver);
        static_cast<CachedResource&>(terminalImage.get()).error(CachedResource::LoadError);
        CHECK(terminalDriver.handle->brokenImageQueries == 0 && terminalImage->imageForRenderer(nullptr) != &Image::nullImage());
    }
    // A loader that cannot be created fails the resource.
    {
        RecordingLoadDriver driver;
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/nohandle.png"), sessionID, nullptr));
        image->load(driver);
        CHECK(driver.started && !image->loader());
        CHECK(image->status() == CachedResource::LoadError && !image->isLoading());
    }
    // Keep-alive requests register with the driver's tracker and, when the loader has left its document loader, keep their status
    // on cancel (the document is going away); otherwise cancelling fails them.
    for (bool detached : { true, false }) {
        RecordingLoadDriver driver;
        driver.handle = adoptRef(*new RecordingLoadHandle);
        driver.handle->detachedOrStopping = detached;
        auto options = CachedResourceLoader::defaultCachedResourceOptions();
        options.keepAlive = true;
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/keepalive.png", options), sessionID, nullptr));
        image->load(driver);
        CHECK(driver.callTrace() == "loadScope,settingsHandle,shouldPerformImageLoad,mayStartLoad,addExtraRequestFields,keepaliveRequestTracker,startResourceLoad");
        CHECK(driver.lastBeaconOrPing && driver.lastSecurityCheck);
        image->cancelLoad();
        CHECK((image->status() == CachedResource::LoadError) == !detached);
        CHECK(!image->isLoading());
    }
    // CachedFont: the trusted types come from the loader handle, and a loader that cannot say refuses the font and cancels the load.
    for (auto trustedTypes : { std::optional<DownloadableBinaryFontTrustedTypes> { }, std::optional { DownloadableBinaryFontTrustedTypes::None }, std::optional { DownloadableBinaryFontTrustedTypes::Any } }) {
        RecordingLoadDriver driver;
        driver.handle = adoptRef(*new RecordingLoadHandle);
        driver.handle->trustedTypes = trustedTypes;
        auto options = CachedResourceLoader::defaultCachedResourceOptions();
        options.destination = FetchOptions::Destination::Font;
        Ref font = adoptRef(*new CachedFont(makeRequest("http://app.test/font.woff2", options), sessionID, nullptr));
        font->beginLoadIfNeeded(driver);
        CHECK(driver.started && font->loader() == static_cast<ResourceLoadHandle*>(driver.handle.get()));
        Ref fontData = SharedBuffer::create(Vector<uint8_t> { 1, 2, 3, 4, 5, 6, 7, 8 });
        static_cast<CachedResource&>(font.get()).finishLoading(fontData.ptr(), { });
        bool refused = !trustedTypes || *trustedTypes == DownloadableBinaryFontTrustedTypes::None;
        CHECK((font->status() == CachedResource::DecodeError) == refused);
        CHECK(driver.handle->cancelCount == (refused ? 1u : 0u));
    }

    // The request origin: the security origin answers for the family, with the web process's access patterns.
    {
        RefPtr svgElement = document->getElementById(AtomString("svg"_s));
        CHECK(svgElement);
        auto& svgImageElement = downcast<HTMLImageElement>(*svgElement);
        CachedImage* svgCachedImage = svgImageElement.cachedImage();
        CHECK(svgCachedImage);
        RequestOrigin* origin = svgCachedImage->origin();
        CHECK(origin);
        auto& securityOrigin = document->securityOrigin();
        CHECK(&origin->securityOrigin() == &securityOrigin);
        CHECK(origin->serialization() == securityOrigin.toString());
        for (auto* target : { "http://app.test/same", "http://other.test/cross", "https://app.test/scheme", "data:text/plain,x" }) {
            URL url { String::fromUTF8(target) };
            CHECK(origin->canRequestURL(url) == securityOrigin.canRequest(url, OriginAccessPatternsForWebProcess::singleton()));
        }
        CHECK(origin->canRequestURL(URL { "http://app.test/same"_s }) && !origin->canRequestURL(URL { "http://other.test/cross"_s }));
        auto crossOptions = CachedResourceLoader::defaultCachedResourceOptions();
        crossOptions.mode = FetchOptions::Mode::Cors;
        CHECK(isRequestCrossOrigin(origin, URL { "http://other.test/cross"_s }, crossOptions));
        CHECK(!isRequestCrossOrigin(origin, URL { "http://app.test/same"_s }, crossOptions));
        crossOptions.mode = FetchOptions::Mode::SameOrigin;
        CHECK(!isRequestCrossOrigin(origin, URL { "http://other.test/cross"_s }, crossOptions));
        CHECK(!isRequestCrossOrigin(nullptr, URL { "http://other.test/cross"_s }, crossOptions));
        // The access-control helper is the CrossOriginAccessControl check with the web process's disabler.
        ResourceResponse denied { URL { "http://other.test/cross"_s }, "text/plain"_s, 0, "UTF-8"_s };
        ResourceResponse allowed { URL { "http://other.test/cross"_s }, "text/plain"_s, 0, "UTF-8"_s };
        allowed.setHTTPHeaderField(HTTPHeaderName::AccessControlAllowOrigin, "*"_s);
        for (auto* response : { &denied, &allowed }) {
            auto viaOrigin = origin->passesAccessControlCheckForResponse(*response, StoredCredentialsPolicy::DoNotUse);
            auto direct = passesAccessControlCheck(*response, StoredCredentialsPolicy::DoNotUse, securityOrigin, &CrossOriginAccessControlCheckDisabler::singleton());
            CHECK(viaOrigin.has_value() == direct.has_value());
        }
        CHECK(origin->passesAccessControlCheckForResponse(allowed, StoredCredentialsPolicy::DoNotUse).has_value() != origin->passesAccessControlCheckForResponse(denied, StoredCredentialsPolicy::DoNotUse).has_value());

        // The SVG image cache: the SVG layer's factory builds it and the image answers sizes through the handle.
        CHECK(svgCachedImage->image() && svgCachedImage->image()->isSVGImage());
        auto cache = SVGImageCacheHandle::create(*svgCachedImage->image());
        CHECK(cache);
        CHECK(cache->resolvedIntrinsicSize(1) == FloatSize(40, 20));
        CHECK(svgImageElement.naturalWidth() == 40 && svgImageElement.naturalHeight() == 20);
        CHECK(svgImageElement.renderer() && svgImageElement.width() == 40 && svgImageElement.height() == 20);
        RefPtr gifElement = document->getElementById(AtomString("gif"_s));
        CHECK(gifElement && downcast<HTMLImageElement>(*gifElement).cachedImage() && !downcast<HTMLImageElement>(*gifElement).cachedImage()->image()->isSVGImage());
    }

    // The real driver (CachedResourceLoader): settings, scope identity, cache policy, image-load decision, frame checks.
    {
        CHECK(realDriver.settingsHandle() && &realDriver.settingsHandle()->settings() == &document->settings());
        CHECK(realDriver.loadScope() && realDriver.loadScope() == realDriver.loadScope());
        auto otherPage = engine.createPage("g2-l-resload-other", 200, 100);
        CHECK(otherPage && otherPage->loadHTML("<!doctype html><p>other", "http://app.test/g2-l-resload-other"));
        otherPage->layout();
        RefPtr<Document> otherDocument = findDocumentByURL("http://app.test/g2-l-resload-other");
        CHECK(otherDocument && otherDocument != document);
        ResourceLoadDriver& otherDriver = otherDocument->cachedResourceLoader();
        CHECK(otherDriver.loadScope() && otherDriver.loadScope() != realDriver.loadScope());
        CHECK(otherDriver.loadScope() == otherDriver.loadScope());
        CHECK(otherDriver.settingsHandle() && &otherDriver.settingsHandle()->settings() == &otherDocument->settings());
        RefPtr svgElement = document->getElementById(AtomString("svg"_s));
        CachedImage* loadedImage = downcast<HTMLImageElement>(*svgElement).cachedImage();
        CHECK(loadedImage);
        auto request = makeRequest("http://app.test/same.png", loadedImage->options());
        request.resourceRequest().setAllowCookies(loadedImage->resourceRequest().allowCookies());
        CHECK(loadedImage->canSkipRevalidation(realDriver, request));
        CHECK(!loadedImage->canSkipRevalidation(otherDriver, request));
        for (auto* target : { "http://app.test/a.png", "data:image/gif;base64,AAAA" }) {
            URL url { String::fromUTF8(target) };
            CHECK(realDriver.cachePolicy(CachedResourceType::ImageResource, url) == document->frame()->loader().subresourceCachePolicy(url));
        }
        bool autoLoad = realLoader.autoLoadImages();
        realLoader.setAutoLoadImages(false);
        CHECK(!realDriver.shouldPerformImageLoad(URL { "http://app.test/a.png"_s }) && realDriver.shouldPerformImageLoad(URL { "data:image/gif;base64,AAAA"_s }));
        realLoader.setAutoLoadImages(true);
        CHECK(realDriver.shouldPerformImageLoad(URL { "http://app.test/a.png"_s }));
        realLoader.setAutoLoadImages(autoLoad);

        // The frame checks: an active document loader lets a load start (a main resource of a frame that finished loading), a
        // loader without a frame never does, and a failed check fails the resource through CachedResource::load.
        Ref image = adoptRef(*new CachedImage(makeRequest("http://app.test/frame.png"), sessionID, nullptr));
        CHECK(realDriver.mayStartLoad(image.get(), false, true));
        CHECK(realDriver.mayStartLoad(image.get(), true, true));
        Ref frameless = CachedResourceLoader::create(nullptr);
        ResourceLoadDriver& framelessDriver = frameless.get();
        CHECK(!framelessDriver.mayStartLoad(image.get(), false, true) && !framelessDriver.mayStartLoad(image.get(), true, false));
        CHECK(framelessDriver.loadScope() == nullptr && framelessDriver.settingsHandle() == nullptr);
        CHECK(framelessDriver.cachePolicy(CachedResourceType::ImageResource, URL { "http://app.test/a.png"_s }) == CachePolicy::Verify);
        image->load(framelessDriver);
        CHECK(image->errorOccurred() && image->status() == CachedResource::LoadError && !image->isLoading());

        // PR #58 L5. The revalidation headers: a load that revalidates carries the validators of the cached response, and the
        // driver's cache policy decides the cache-control header (Revalidate asks the network to check, Verify does not).
        for (auto policy : { CachePolicy::Revalidate, CachePolicy::Verify }) {
            RecordingLoadDriver driver;
            driver.handle = adoptRef(*new RecordingLoadHandle);
            driver.policy = policy;
            Ref original = adoptRef(*new CachedImage(makeRequest("http://app.test/reval.png"), sessionID, nullptr));
            ResourceResponse validators { URL { "http://app.test/reval.png"_s }, "image/png"_s, 0, String() };
            validators.setHTTPHeaderField(HTTPHeaderName::LastModified, "Wed, 21 Oct 2015 07:28:00 GMT"_s);
            validators.setHTTPHeaderField(HTTPHeaderName::ETag, "\"g2l\""_s);
            original->setResponse(WTF::move(validators));
            Ref revalidating = adoptRef(*new CachedImage(makeRequest("http://app.test/reval.png"), sessionID, nullptr));
            revalidating->setResourceToRevalidate(original.ptr());
            CHECK(revalidating->isCacheValidator());
            revalidating->load(driver);
            CHECK(driver.started);
            CHECK(driver.startedRequest.httpHeaderField(HTTPHeaderName::IfModifiedSince) == "Wed, 21 Oct 2015 07:28:00 GMT"_s);
            CHECK(driver.startedRequest.httpHeaderField(HTTPHeaderName::IfNoneMatch) == "\"g2l\""_s);
            CHECK((driver.startedRequest.httpHeaderField(HTTPHeaderName::CacheControl) == "max-age=0"_s) == (policy == CachePolicy::Revalidate));
            CHECK(driver.startedRequest.httpHeaderField(HTTPHeaderName::CacheControl).isEmpty() == (policy == CachePolicy::Verify));
        }

        // The decision of mayStartLoad as a function of the state it reads (the real function): back/forward cache of the top
        // document and of the document, the beacon exemption, and the three security-state checks, in this order.
        {
            using Refusal = CachedResourceLoader::LoadStartRefusal;
            using State = CachedResourceLoader::LoadStartState;
            using Cache = State::BackForwardCache;
            auto refusal = [](const State& state, bool beaconOrPing, bool securityCheck) { return CachedResourceLoader::refusalToStartLoad(state, beaconOrPing, securityCheck); };
            State open;
            for (bool beacon : { false, true }) {
                for (bool security : { false, true })
                    CHECK(!refusal(open, beacon, security));
            }
            State aboutTo; aboutTo.topDocument = Cache::AboutToEnter;
            State inCache; inCache.topDocument = Cache::In;
            State documentInCache; documentInCache.document = Cache::In;
            for (bool security : { false, true }) {
                CHECK(refusal(aboutTo, false, security) == Refusal::AboutToEnterBackForwardCache);
                CHECK(!refusal(aboutTo, true, security));
                for (bool beacon : { false, true }) {
                    CHECK(refusal(inCache, beacon, security) == Refusal::InBackForwardCache);
                    CHECK(refusal(documentInCache, beacon, security) == Refusal::DocumentInBackForwardCache);
                }
            }
            State aboutToAndDocument = aboutTo; aboutToAndDocument.document = Cache::In;
            CHECK(refusal(aboutToAndDocument, false, true) == Refusal::AboutToEnterBackForwardCache);
            CHECK(refusal(aboutToAndDocument, true, true) == Refusal::DocumentInBackForwardCache);
            State provisional; provisional.frameIsProvisional = true;
            State noLoader; noLoader.hasActiveDocumentLoader = false;
            State stopping; stopping.activeDocumentLoaderIsStopping = true;
            State all = provisional; all.hasActiveDocumentLoader = false; all.activeDocumentLoaderIsStopping = true;
            State noLoaderStopping = noLoader; noLoaderStopping.activeDocumentLoaderIsStopping = true;
            CHECK(refusal(provisional, false, true) == Refusal::ProvisionalFrame);
            CHECK(refusal(noLoader, false, true) == Refusal::NoActiveDocumentLoader);
            CHECK(refusal(stopping, false, true) == Refusal::ActiveDocumentLoaderStopping);
            CHECK(refusal(all, false, true) == Refusal::ProvisionalFrame);
            CHECK(refusal(noLoaderStopping, false, true) == Refusal::NoActiveDocumentLoader);
            for (auto* state : { &provisional, &noLoader, &stopping, &all }) {
                // Without the security check, and for beacons and pings, the security-state checks do not apply.
                CHECK(!refusal(*state, false, false));
                CHECK(!refusal(*state, true, true));
                CHECK(!refusal(*state, true, false));
            }
            State cacheBeforeSecurity = provisional; cacheBeforeSecurity.topDocument = Cache::In;
            CHECK(refusal(cacheBeforeSecurity, false, true) == Refusal::InBackForwardCache);
        }

        // The state the real loader reads from the frame and the documents, and the answer of the real driver for it.
        {
            using State = CachedResourceLoader::LoadStartState;
            using Cache = State::BackForwardCache;
            auto expect = [](const std::optional<State>& state, Cache top, Cache own) {
                return state && state->topDocument == top && state->document == own && !state->frameIsProvisional && state->hasActiveDocumentLoader && !state->activeDocumentLoaderIsStopping;
            };
            Ref probe = adoptRef(*new CachedImage(makeRequest("http://app.test/state.png"), sessionID, nullptr));
            CHECK(expect(realLoader.loadStartState(), Cache::Not, Cache::Not));
            CHECK(!CachedResourceLoader::create(nullptr)->loadStartState());
            for (auto cacheState : { Document::AboutToEnterBackForwardCache, Document::InBackForwardCache }) {
                bool aboutToEnter = cacheState == Document::AboutToEnterBackForwardCache;
                Cache expected = aboutToEnter ? Cache::AboutToEnter : Cache::In;
                document->setBackForwardCacheState(cacheState);
                CHECK(expect(realLoader.loadStartState(), expected, expected));
                CHECK(!realDriver.mayStartLoad(probe.get(), false, true));
                CHECK(realDriver.mayStartLoad(probe.get(), true, true) == aboutToEnter);
                Ref refused = adoptRef(*new CachedImage(makeRequest("http://app.test/bfcache.png"), sessionID, nullptr));
                refused->load(realDriver);
                CHECK(refused->errorOccurred() && !refused->loader() && !refused->isLoading());
                document->setBackForwardCacheState(Document::NotInBackForwardCache);
            }
            CHECK(realDriver.mayStartLoad(probe.get(), false, true));

            // A loader of this frame that is bound to another document (as a child frame's loader is bound to its own document):
            // the top document's state and the loader's own document's state are read separately.
            RefPtr<Document> ownDocument = otherDocument;
            Ref composite = CachedResourceLoader::create(document->loader());
            composite->setDocument(ownDocument.get());
            ResourceLoadDriver& compositeDriver = composite.get();
            CHECK(expect(composite->loadStartState(), Cache::Not, Cache::Not));
            document->setBackForwardCacheState(Document::InBackForwardCache);
            CHECK(expect(composite->loadStartState(), Cache::In, Cache::Not));
            CHECK(!compositeDriver.mayStartLoad(probe.get(), false, true) && !compositeDriver.mayStartLoad(probe.get(), true, true));
            document->setBackForwardCacheState(Document::NotInBackForwardCache);
            ownDocument->setBackForwardCacheState(Document::InBackForwardCache);
            CHECK(expect(composite->loadStartState(), Cache::Not, Cache::In));
            CHECK(!compositeDriver.mayStartLoad(probe.get(), false, true) && !compositeDriver.mayStartLoad(probe.get(), true, true));
            CHECK(realDriver.mayStartLoad(probe.get(), false, true));
            ownDocument->setBackForwardCacheState(Document::NotInBackForwardCache);
            document->setBackForwardCacheState(Document::AboutToEnterBackForwardCache);
            CHECK(expect(composite->loadStartState(), Cache::AboutToEnter, Cache::Not));
            CHECK(!compositeDriver.mayStartLoad(probe.get(), false, true) && compositeDriver.mayStartLoad(probe.get(), true, true));
            document->setBackForwardCacheState(Document::NotInBackForwardCache);
            CHECK(compositeDriver.mayStartLoad(probe.get(), false, true));
        }

        // The real driver adds the frame loader's extra fields, hands the strategy a loader that the runtime's checked downcast
        // accepts (and that it refuses for a foreign handle), and answers a loader without a frame without touching one (PR #58 L1, L2).
        {
            ResourceRequest viaDriver { URL { "http://app.test/extra.png"_s } };
            ResourceRequest direct = viaDriver;
            ResourceRequest untouched = viaDriver;
            realDriver.addExtraRequestFields(viaDriver);
            document->frame()->loader().updateRequestAndAddExtraFields(direct, IsMainResource::No, FrameLoadType::Standard, ShouldUpdateAppInitiatedValue::Yes);
            CHECK(ResourceRequest::equal(viaDriver, direct));
            CHECK(!ResourceRequest::equal(viaDriver, untouched));

            Ref loaderProbe = adoptRef(*new CachedImage(makeRequest("data:image/gif;base64,R0lGODlhAQABAAAAACH5BAEKAAEALAAAAAABAAEAAAICTAEAOw=="), sessionID, nullptr));
            RefPtr<ResourceLoadHandle> started;
            bool startCompleted = false;
            realDriver.startResourceLoad(loaderProbe.get(), ResourceRequest { URL { loaderProbe->url() } }, loaderProbe->options(), [&](RefPtr<ResourceLoadHandle>&& loader) {
                startCompleted = true;
                started = WTF::move(loader);
            });
            CHECK(startCompleted && started);
            RefPtr runtimeLoader = SubresourceLoader::from(started.get());
            CHECK(runtimeLoader && static_cast<ResourceLoadHandle*>(runtimeLoader.get()) == started.get());
            if (started)
                started->cancelLoad();
            auto foreign = adoptRef(*new RecordingLoadHandle);
            CHECK(!SubresourceLoader::from(foreign.ptr()) && !SubresourceLoader::from(nullptr));

            Ref frameless = CachedResourceLoader::create(nullptr);
            ResourceLoadDriver& framelessDriver = frameless.get();
            ResourceRequest framelessRequest { URL { "http://app.test/frameless"_s } };
            framelessDriver.addExtraRequestFields(framelessRequest);
            CHECK(ResourceRequest::equal(framelessRequest, ResourceRequest { URL { "http://app.test/frameless"_s } }));
            bool framelessCompleted = false;
            RefPtr<ResourceLoadHandle> framelessLoader = foreign.ptr();
            framelessDriver.startResourceLoad(loaderProbe.get(), ResourceRequest { URL { loaderProbe->url() } }, loaderProbe->options(), [&](RefPtr<ResourceLoadHandle>&& loader) {
                framelessCompleted = true;
                framelessLoader = WTF::move(loader);
            });
            CHECK(framelessCompleted && !framelessLoader);
            bool pingCompleted = false;
            ResourceError pingError;
            framelessDriver.startPingLoad(framelessRequest, HTTPHeaderMap { }, loaderProbe->options(), ContentSecurityPolicyImposition::DoPolicyCheck, [&](const ResourceError& error, const ResourceResponse&) {
                pingCompleted = true;
                pingError = error;
            });
            CHECK(pingCompleted && !pingError.isNull());
        }

        // The scope token lives with the document that the loader is bound to: stable for one document, new for another,
        // gone with the document, and never reused for a later binding (PR #58 L4).
        {
            Ref bound = CachedResourceLoader::create(nullptr);
            ResourceLoadDriver& boundDriver = bound.get();
            CHECK(!boundDriver.loadScope());
            bound->setDocument(document.get());
            auto first = boundDriver.loadScope();
            CHECK(first && first == boundDriver.loadScope());
            bound->setDocument(document.get());
            CHECK(boundDriver.loadScope() == first);
            bound->setDocument(otherDocument.get());
            auto second = boundDriver.loadScope();
            CHECK(second && second != first && second == boundDriver.loadScope());
            bound->setDocument(nullptr);
            CHECK(!boundDriver.loadScope());
            bound->setDocument(document.get());
            CHECK(boundDriver.loadScope() && boundDriver.loadScope() != first);
        }

        // The state that no ordinary load leaves a page in. Stopping: the document loader that stops its loads reports it to a
        // resource that is cancelled inside the stop. A provisional frame cannot be produced here (MargenFrameLoaderClient ignores every
        // navigation policy, so no navigation starts): that branch is checked through the decision function above.
        {
            auto stopPage = engine.createPage("g2-l-resload-stop", 200, 100);
            CHECK(stopPage && stopPage->loadHTML("<!doctype html><p>stop", "http://app.test/g2-l-resload-stop"));
            stopPage->layout();
            RefPtr<Document> stopDocument = findDocumentByURL("http://app.test/g2-l-resload-stop");
            CHECK(stopDocument && stopDocument->loader() && stopDocument->frame());
            auto& stopLoader = stopDocument->cachedResourceLoader();
            Ref pending = adoptRef(*new CachedImage(makeRequest("http://app.test/pending.png"), sessionID, nullptr));
            pending->load(stopLoader);
            CHECK(pending->loader() && pending->isLoading());
            StopObserver stopObserver;
            StopObserver* observer = &stopObserver;
            observer->loader = &stopLoader;
            observer->probe = pending.ptr();
            pending->addClient(*observer);
            stopDocument->loader()->stopLoading();
            CHECK(observer->notified >= 1 && observer->state);
            CHECK(observer->state && observer->state->activeDocumentLoaderIsStopping && observer->state->hasActiveDocumentLoader && !observer->state->frameIsProvisional);
            CHECK(observer->refusedWithSecurityCheck && observer->allowedWithoutSecurityCheck && observer->allowedForBeacon);
            pending->removeClient(*observer);
            CHECK(!stopLoader.loadStartState()->activeDocumentLoaderIsStopping);
        }
    }
    std::puts("G2 L plumbing PASS: load driver order and failure states, loader handle operations, request origin, SVG image cache, scope identity, revalidation headers, load-start decision and states, frame handling, checked loader downcast, scope binding");
}

// G3 Z (closing step): the switches that the earlier plumbing checks do not reach, each with an observable result that
// is wrong when the switch is broken (lead, PR #37 finding 3: ChildChangeInvalidation on ContainerNode and CharacterData,
// <use> event retargeting through eventRetargetingHost(), rebuildElements, the shadow-root side of
// TreeScope::styleSheets(), the widget scope), plus the Z removals (production animation resolver, tree scope
// collections, the style layer's media query, sizes and transform operations).
namespace {
class ClosingRecordingListener final : public WebCore::EventListener {
public:
    static Ref<ClosingRecordingListener> create() { return adoptRef(*new ClosingRecordingListener); }
    void handleEvent(WebCore::ScriptExecutionContext&, WebCore::Event& event) final
    {
        ++count;
        lastTarget = event.target();
    }
    unsigned count { 0 };
    RefPtr<WebCore::EventTarget> lastTarget;
private:
    ClosingRecordingListener() : EventListener(CPPEventListenerType) { }
};
}

static void checkClosingLayer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-z-closing";
    auto page = engine.createPage("g3-z-closing", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style>
        #empty:empty { display: none }
        #text:empty { display: none }
        #parent:has(> .marker) { display: none }
        </style><body style="margin:0">
        <div id="empty"></div><p id="text">x</p><div id="parent"><i>a</i></div>
        <div id="first"></div><b id="sib">s</b><div id="host"></div>
        <svg id="svg" width="100" height="100" viewBox="0 0 50 50"><defs id="defs"><rect id="r" width="10" height="10"/></defs><use id="u" href="#r" x="3" y="4"/></svg>
        <input id="img" type="image" src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7">)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto update = [&] { document->updateStyleIfNeeded(); document->updateLayout(); };

    // ChildChangeInvalidation of ContainerNode: appending a child ends :empty, a child matching :has(> .marker) starts it, a
    // previous sibling changes the sibling combinator. The renderer follows display, so a lost invalidation keeps the old one.
    {
        auto& empty = element("empty");
        CHECK(!empty.renderer());
        CHECK(!empty.appendChild(document->createElementForBindings("span"_s).releaseReturnValue()).hasException());
        update();
        CHECK(empty.renderer());

        auto& parent = element("parent");
        CHECK(parent.renderer());
        Ref marker = document->createElementForBindings("b"_s).releaseReturnValue();
        marker->setAttributeWithoutSynchronization(HTMLNames::classAttr, "marker"_s);
        CHECK(!parent.appendChild(marker.copyRef()).hasException());
        update();
        CHECK(!parent.renderer());
        CHECK(!parent.removeChild(marker).hasException());
        update();
        CHECK(parent.renderer());
    }
    // ChildChangeInvalidation of CharacterData: a text node whose data becomes empty makes its parent :empty.
    {
        auto& text = element("text");
        CHECK(text.renderer());
        RefPtr data = dynamicDowncast<CharacterData>(text.firstChild());
        CHECK(data);
        data->setData(emptyString());
        update();
        CHECK(!text.renderer());
        data->setData("again"_s);
        update();
        CHECK(text.renderer());
    }

    // TreeScope::styleSheets(): the document's collection and a shadow root's own collection; a <style> in the shadow root
    // registers with the shadow root's collection only, and styles the shadow tree.
    {
        auto& host = element("host");
        ShadowRootInit init { };
        init.mode = ShadowRootMode::Open;
        auto shadow = host.attachShadow(init);
        CHECK(!shadow.hasException());
        Ref root = shadow.releaseReturnValue();
        auto& documentSheets = document->treeScope().styleSheets();
        auto& rootSheets = root->treeScope().styleSheets();
        CHECK(&documentSheets != &rootSheets);
        CHECK(&rootSheets == &root->styleSheetCollection());
        unsigned documentSheetCount = documentSheets.styleSheetsForStyleSheetList().size();
        CHECK(!rootSheets.styleSheetsForStyleSheetList().size());
        auto setMarkup = root->setInnerHTML("<style>#sb { display: none }</style><b id=\"sb\">x</b><i id=\"si\">y</i>"_s);
        CHECK(!setMarkup.hasException());
        update();
        CHECK(rootSheets.styleSheetsForStyleSheetList().size() == 1);
        CHECK(documentSheets.styleSheetsForStyleSheetList().size() == documentSheetCount);
        RefPtr hidden = root->getElementById(AtomString("sb"_s));
        RefPtr shown = root->getElementById(AtomString("si"_s));
        CHECK(hidden && shown);
        CHECK(!hidden->renderer() && shown->renderer());
        CHECK(&hidden->treeScope().styleSheets() == &rootSheets);
        CHECK(&element("empty").treeScope().styleSheets() == &documentSheets);
    }

    // The widget scope: nested dom scopes count in the render layer's counter, the outermost closes it.
    {
        CHECK(!WidgetHierarchyUpdatesSuspensionScope::isSuspended());
        {
            WidgetHierarchyUpdatesScope outer;
            CHECK(WidgetHierarchyUpdatesSuspensionScope::isSuspended());
            {
                WidgetHierarchyUpdatesScope inner;
                CHECK(WidgetHierarchyUpdatesSuspensionScope::isSuspended());
            }
            CHECK(WidgetHierarchyUpdatesSuspensionScope::isSuspended());
        }
        CHECK(!WidgetHierarchyUpdatesSuspensionScope::isSuspended());
    }

    // <use>: the instance's event target is the <use> element for a listener outside (eventRetargetingHost()), and
    // rebuildElements (ContainerNode's mutation guard, the SVG namespace provider) rebuilds the queued <use>.
    {
        auto& use = element("u");
        RefPtr shadowRoot = use.userAgentShadowRoot();
        CHECK(shadowRoot);
        RefPtr instance = shadowRoot->firstElementChild();
        CHECK(instance && instance->isSVGElement());
        CHECK(instance->eventRetargetingHost() == &use);
        CHECK(!use.eventRetargetingHost());
        auto listener = ClosingRecordingListener::create();
        document->addEventListener(eventNames().clickEvent, listener.copyRef(), { });
        Ref event = Event::create(eventNames().clickEvent, Event::CanBubble::Yes, Event::IsCancelable::Yes, Event::IsComposed::Yes);
        instance->dispatchEvent(event);
        CHECK(listener->count == 1);
        CHECK(listener->lastTarget == &use);
        document->removeEventListener(eventNames().clickEvent, listener.get(), { });

        CHECK(document->extension(DocumentExtensionSlot::SVG));
        auto& extensions = document->svgExtensions();
        RefPtr before = use.userAgentShadowRoot()->firstChild();
        // ContainerNode::removeChild ends in rebuildSVGExtensionsElementsIfNecessary (appendChild does not): the queued <use>
        // gets its href re-evaluated and its user agent shadow tree rebuilt on the next update.
        Ref comment = document->createComment("rebuild"_s);
        CHECK(!element("defs").appendChild(comment.get()).hasException());
        update();
        CHECK(use.userAgentShadowRoot()->firstChild() == before);
        extensions.addElementToRebuild(downcast<SVGElement>(use));
        CHECK(!element("defs").removeChild(comment.get()).hasException());
        CHECK(document->hasElementWithPendingUserAgentShadowTreeUpdate(use));
        update();
        RefPtr after = use.userAgentShadowRoot() ? use.userAgentShadowRoot()->firstChild() : nullptr;
        CHECK(after && after != before);
    }

    // The animation layer installs the production element resolver: it answers the element's own slot.
    {
        auto& box = element("first");
        CHECK(!ElementAnimationExtension::resolve(box));
        box.ensureKeyframeEffectStack({ });
        CHECK(ElementAnimationExtension::resolve(box));
        CHECK(ElementAnimationExtension::resolve(box) == box.elementExtension(ElementExtensionSlot::Animation));
    }

    // The style layer's media query, sizes and transform operations are the constructions their callers made.
    {
        auto& style = DOMLayerRegistry::style();
        auto printQueries = MQ::MediaQueryParser::parse("print"_s, document->cssParserContext());
        auto screenQueries = MQ::MediaQueryParser::parse("screen and (min-width: 1px)"_s, document->cssParserContext());
        MQ::MediaQueryEvaluator evaluator { screenAtom(), *document };
        CHECK(style.evaluateMediaQueryList(*document, screenAtom(), screenQueries) == evaluator.evaluate(screenQueries));
        CHECK(style.evaluateMediaQueryList(*document, screenAtom(), screenQueries));
        CHECK(!style.evaluateMediaQueryList(*document, screenAtom(), printQueries));
        CHECK(style.mediaQueryDynamicDependencies(*document, screenAtom(), screenQueries) == evaluator.collectDynamicDependencies(screenQueries));
        CHECK(style.mediaQueryDynamicDependencies(*document, screenAtom(), screenQueries).contains(MQ::MediaQueryDynamicDependency::Viewport));
        auto sizes = style.parseSizesAttribute(*document, "(min-width: 1px) 123px, 50px"_s);
        SizesAttributeParser parser("(min-width: 1px) 123px, 50px"_s, *document);
        CHECK(sizes.dynamicMediaQueryResults.size() == parser.dynamicMediaQueryResults().size());
        CHECK(sizes.effectiveSize == parser.effectiveSize());
        CHECK(sizes.effectiveSize && *sizes.effectiveSize == 123);
        CHECK(!sizes.isAuto);
        auto transform = style.parseTransformListToMatrix(*document, "translate(10px, 20px)"_s);
        CHECK(transform.status == DOMStyleLayer::ParsedTransformList::Status::Matrix);
        CHECK(transform.is2D && transform.matrix.e() == 10 && transform.matrix.f() == 20);
        CHECK(style.parseTransformListToMatrix(*document, "none"_s).status == DOMStyleLayer::ParsedTransformList::Status::None);
        CHECK(style.parseTransformListToMatrix(*document, "translate(50%, 0)"_s).status == DOMStyleLayer::ParsedTransformList::Status::SyntaxError);
        CHECK(style.parseTransformListToMatrix(*document, "rotateX(10deg)"_s).status == DOMStyleLayer::ParsedTransformList::Status::Matrix);
        CHECK(!style.parseTransformListToMatrix(*document, "rotateX(10deg)"_s).is2D);
    }

    // The single image attach operation: Always replaces the loader image, OnlyIfNoImage leaves an existing one alone and
    // reports it; a renderer that is not a RenderImage refuses both.
    {
        auto& img = element("img");
        auto* handle = img.rendererHandle();
        CHECK(handle && handle->isImageRenderer());
        auto& renderImage = downcast<RenderImage>(*img.renderer());
        auto* cached = renderImage.imageResource().cachedImage();
        CHECK(cached);
        CHECK(!handle->attachImageResource(cached, ImageResourceAttach::OnlyIfNoImage));
        CHECK(renderImage.imageResource().cachedImage() == cached);
        CHECK(handle->attachImageResource(nullptr, ImageResourceAttach::Always));
        CHECK(!renderImage.imageResource().cachedImage());
        CHECK(handle->attachImageResource(cached, ImageResourceAttach::OnlyIfNoImage));
        CHECK(renderImage.imageResource().cachedImage() == cached);
        auto* boxHandle = element("empty").rendererHandle();
        CHECK(boxHandle);
        CHECK(!boxHandle->attachImageResource(cached, ImageResourceAttach::Always));
    }
    std::puts("G3 Z plumbing PASS: child-change invalidation, tree scope sheets, widget scope, use retargeting and rebuild, animation resolver, media query/sizes/transform operations, image attach");
}


// G3 Z (PR #56 review M2): the checks that run BEFORE any Page exists. A document created before the first Page (the
// embedding host's standalone-document entry, or a DOM-only harness inside the full engine) must see the real DOM layers: the
// registry answers with the registered style and render layers, so IntersectionObserver margins are validated and kept,
// DOMMatrix parses `none` and absolute transforms, and media queries are answered by media type. The same operations are run
// against the standalone (null) style layer, the registration set of a build without upper layers, and must agree with the real
// layer wherever the standalone contract can: margins, `none`, media types. A registry that is not installed before the first
// Page, or a null layer that answers a constant, fails here.
static String marginBoxString(const WebCore::IntersectionObserverMarginBox& box)
{
    using namespace WebCore;
    StringBuilder builder;
    for (auto side : allBoxSides) {
        auto& edge = box.at(side);
        if (auto percentage = edge.tryPercentage())
            builder.append(percentage->value, "%"_s, side != BoxSide::Left ? " "_s : ""_s);
        else
            builder.append(edge.tryDimension()->resolveZoom(Style::ZoomFactor::none()), "px"_s, side != BoxSide::Left ? " "_s : ""_s);
    }
    return builder.toString();
}

static void checkLayersBeforeAnyPage()
{
    using namespace WebCore;
    CHECK(DocumentServicesProvider::nonUtilityPageCount() == 0);
    bool pageExists = false;
    Page::forEachPage([&](Page&) { pageExists = true; });
    CHECK(!pageExists);

    // The registry serves the registered layers, not the null ones.
    auto& nullStyle = nullDOMStyleLayer();
    CHECK(&DOMLayerRegistry::style() != &nullStyle);
    CHECK(&DOMLayerRegistry::render().editingLayout() != &nullEditingLayoutQueries());

    Ref settings = Settings::create();
    Ref document = Document::create(settings.get(), URL { "http://app.test/before-any-page"_s });
    CHECK(!document->page());

    auto parseMargin = [](DOMStyleLayer& layer, const char* text) -> std::optional<String> {
        String margin = String::fromUTF8(text);
        auto result = layer.parseIntersectionObserverMargin(margin, "rootMargin"_s);
        if (result.hasException())
            return std::nullopt;
        return marginBoxString(result.returnValue());
    };
    auto& real = DOMLayerRegistry::style();

    // Margins: valid input keeps its values (through the IntersectionObserver constructor, the real caller, and the layers).
    {
        Ref callback = D2IntersectionCallback::create(document);
        IntersectionObserver::Init init { Ref<Document>(document), "10px"_s, "5%"_s, 0.0 };
        auto observerResult = IntersectionObserver::create(document, WTF::move(callback), WTF::move(init));
        CHECK(!observerResult.hasException());
        Ref observer = observerResult.releaseReturnValue();
        CHECK(observer->rootMargin() == "10px 10px 10px 10px"_s);
        CHECK(observer->scrollMargin() == "5% 5% 5% 5%"_s);

        Ref invalidCallback = D2IntersectionCallback::create(document);
        IntersectionObserver::Init invalid { Ref<Document>(document), "banana"_s, "0px"_s, 0.0 };
        auto invalidResult = IntersectionObserver::create(document, WTF::move(invalidCallback), WTF::move(invalid));
        CHECK(invalidResult.hasException() && invalidResult.exception().code() == ExceptionCode::SyntaxError);
        Ref invalidScrollCallback = D2IntersectionCallback::create(document);
        IntersectionObserver::Init invalidScroll { Ref<Document>(document), "0px"_s, "10"_s, 0.0 };
        auto invalidScrollResult = IntersectionObserver::create(document, WTF::move(invalidScrollCallback), WTF::move(invalidScroll));
        CHECK(invalidScrollResult.hasException() && invalidScrollResult.exception().code() == ExceptionCode::SyntaxError);
    }
    struct MarginCase { const char* text; const char* expected; }; // expected null: SyntaxError
    static constexpr MarginCase marginCases[] = {
        { "", "0px 0px 0px 0px" }, { "   ", "0px 0px 0px 0px" }, { "10px", "10px 10px 10px 10px" },
        { "10px 20px", "10px 20px 10px 20px" }, { "1px 2px 3px", "1px 2px 3px 2px" }, { "1px 2px 3px 4px", "1px 2px 3px 4px" },
        { "5%", "5% 5% 5% 5%" }, { "0", "0px 0px 0px 0px" }, { "0 10%", "0px 10% 0px 10%" }, { " 7px  8% ", "7px 8% 7px 8%" },
        { "1in", "96px 96px 96px 96px" }, { "1pc 1pt", "16px 1.3333334px 16px 1.3333334px" },
        { "10", nullptr }, { "1em", nullptr }, { "banana", nullptr }, { "1px 2px 3px 4px 5px", nullptr }, { "10px,", nullptr },
        { "10px 20", nullptr }, { "5deg", nullptr }, { "-", nullptr },
    };
    for (auto& marginCase : marginCases) {
        auto realResult = parseMargin(real, marginCase.text);
        auto standalone = parseMargin(nullStyle, marginCase.text);
        if (!marginCase.expected) {
            CHECK(!realResult);
            CHECK(!standalone);
            continue;
        }
        CHECK(realResult && *realResult == String::fromUTF8(marginCase.expected));
        CHECK(standalone && *standalone == *realResult);
    }

    // Transforms: `none` is the identity, an absolute list parses, an unparsable one is a SyntaxError, all before any Page.
    {
        Ref matrix = DOMMatrix::create(TransformationMatrix { }, DOMMatrixReadOnly::Is2D::Yes);
        CHECK(!matrix->setMatrixValue(document, "translate(10px, 20px)"_s).hasException());
        CHECK(matrix->transformationMatrix().e() == 10 && matrix->transformationMatrix().f() == 20);
        CHECK(!matrix->setMatrixValue(document, "none"_s).hasException());
        CHECK(matrix->isIdentity());
        CHECK(!matrix->setMatrixValue(document, " NONE "_s).hasException());
        CHECK(matrix->isIdentity());
        auto rotated = matrix->setMatrixValue(document, "rotateX(10deg)"_s);
        CHECK(!rotated.hasException() && !matrix->is2D());
        CHECK(matrix->setMatrixValue(document, "banana"_s).hasException());
        CHECK(matrix->setMatrixValue(document, "translate(50%, 0)"_s).hasException());
    }
    {
        using Status = DOMStyleLayer::ParsedTransformList::Status;
        for (auto* layer : { &real, &nullStyle }) {
            CHECK(layer->parseTransformListToMatrix(document, "none"_s).status == Status::None);
            CHECK(layer->parseTransformListToMatrix(document, "  none "_s).status == Status::None);
            CHECK(layer->parseTransformListToMatrix(document, "NoNe"_s).status == Status::None);
            CHECK(layer->parseTransformListToMatrix(document, "banana"_s).status == Status::SyntaxError);
            CHECK(layer->parseTransformListToMatrix(document, "none none"_s).status == Status::SyntaxError);
        }
        // The real layer parses the absolute list; the standalone layer has no transform parser and reports a SyntaxError.
        CHECK(real.parseTransformListToMatrix(document, "translate(10px, 20px)"_s).status == Status::Matrix);
        CHECK(nullStyle.parseTransformListToMatrix(document, "translate(10px, 20px)"_s).status == Status::SyntaxError);
    }

    // Media queries: answered by media type before any Page, not true for every list.
    {
        struct MediaCase { const char* text; bool screen; bool print; };
        static constexpr MediaCase mediaCases[] = {
            { "", true, true }, { "all", true, true }, { "screen", true, false }, { "print", false, true },
            { "not print", true, false }, { "not screen", false, true }, { "only screen", true, false },
            { "print, screen", true, true }, { "print, braille", false, true }, { "screen and (min-width: 1px)", false, false },
            { "not screen and (min-width: 1px)", false, true },
        };
        for (auto& mediaCase : mediaCases) {
            auto queries = MQ::MediaQueryParser::parse(String::fromUTF8(mediaCase.text), document->cssParserContext());
            CHECK(real.evaluateMediaQueryList(document, screenAtom(), queries) == mediaCase.screen);
            CHECK(real.evaluateMediaQueryList(document, printAtom(), queries) == mediaCase.print);
            CHECK(nullStyle.evaluateMediaQueryList(document, screenAtom(), queries) == mediaCase.screen);
            CHECK(nullStyle.evaluateMediaQueryList(document, printAtom(), queries) == mediaCase.print);
        }
    }
    std::puts("G3 Z plumbing PASS (before any Page): registered layers, margins, none/absolute transforms, media types; standalone layer parity");
}

// G3 Z2 (closing part 2): the declaration split of Z36 (free functions of Position and VisibleSelection, renderViewOf and
// Style::documentScope, the dom-side Document::hasRenderView), the isVisibleForStyle move, Path through the paint backend (G6 P3) and the filter
// appliers through the paint backend (G6 P9). Every assertion is on observable behaviour (geometry, directions, identity, which effect has which
// applier), not on the code paths.
static void checkZ2Layer(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-z2";
    auto page = engine.createPage("g3-z2", 400, 400);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><body style="margin:0">
        <p id="p1" style="margin:0">Hello  world again</p>
        <p id="rtl" dir="rtl" style="margin:0">abc</p>
        <div id="vh" style="visibility:hidden">invisible</div>
        <span id="hidden" style="display:none">gone</span>
        <div id="empty" style="margin:0"></div>)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };
    auto firstText = [&](Element& parent) -> Text& {
        auto* text = dynamicDowncast<Text>(parent.firstChild());
        CHECK(text);
        return *text;
    };

    // Document: the render tree and the style scope are reached through the layers' accessors; dom only asks hasRenderView().
    CHECK(document->hasRenderView() && document->hasLivingRenderTree());
    RenderView* view = renderViewOf(*document);
    CHECK(view && view->isRenderView() && &view->document() == document.get());
    CHECK(renderViewOf(*document) == view);
    auto& scope = Style::documentScope(*document);
    CHECK(&Style::documentScope(*document) == &scope);
    CHECK(&Style::documentScope(std::as_const(*document)) == &scope);
    CHECK(&scope.document() == document.get());
    {
        Ref settings = Settings::create();
        Ref bare = Document::create(settings.get(), URL { "http://app.test/z2-bare"_s });
        CHECK(!bare->hasRenderView() && !bare->hasLivingRenderTree());
        CHECK(!renderViewOf(bare.get()));
        CHECK(&Style::documentScope(bare.get()).document() == bare.ptr());
    }

    // Position's layout half (free functions): the rendered facts of a text position.
    Text& helloText = firstText(element("p1"));
    Position start { &helloText, 0 };
    Position middle { &helloText, 5 };
    CHECK(isCandidate(start) && isCandidate(middle));
    CHECK(isCandidate(start, AllowUserSelectNone::Yes) && isCandidate(start, AllowUserSelectNone::No));
    CHECK(isRenderedCharacter(start));
    CHECK(primaryDirection(start) == TextDirection::LTR);
    CHECK(primaryDirection(Position { &firstText(element("rtl")), 0 }) == TextDirection::RTL);
    CHECK(rendersInDifferentPosition(start, middle) && !rendersInDifferentPosition(start, start));
    auto [startRenderer, startOffset] = rendererAndOffset(start);
    CHECK(startRenderer == helloText.renderer() && !startOffset);
    auto [startText, startTextOffset] = resolvedTextRendererAndOffset(middle);
    CHECK(startText == helloText.renderer() && startTextOffset == 5);
    auto box = inlineBoxAndOffset(start, Affinity::Downstream);
    CHECK(box.box && !box.offset);
    CHECK(inlineBoxAndOffset(start, Affinity::Downstream, TextDirection::LTR).box == box.box);
    auto& editingLayer = DOMLayerRegistry::render().editingLayout();
    CHECK(downstream(start) == editingLayer.downstream(start, CannotCrossEditingBoundary) && upstream(start) == editingLayer.upstream(start, CannotCrossEditingBoundary));
    CHECK(downstream(middle, CanCrossEditingBoundary) == editingLayer.downstream(middle, CanCrossEditingBoundary) && isCandidate(start) == editingLayer.isCandidate(start, AllowUserSelectNone::No));
    CHECK(downstream(start).containerNode() == &helloText && upstream(middle).containerNode() == &helloText);
    CHECK(hasRenderedNonAnonymousDescendantsWithHeight(*element("p1").renderer()));
    CHECK(!hasRenderedNonAnonymousDescendantsWithHeight(*element("empty").renderer()));
    // What is not rendered is not a candidate and has no box.
    Position hiddenPosition { &firstText(element("hidden")), 0 };
    CHECK(!element("hidden").renderer() && !isCandidate(hiddenPosition) && !rendererAndOffset(hiddenPosition).first);
    CHECK(!inlineBoxAndOffset(hiddenPosition, Affinity::Downstream).box);
    // PositionIterator::isCandidate answers as the Position it stands for.
    CHECK(isCandidate(PositionIterator(start)) == isCandidate(start) && isCandidate(PositionIterator(middle)));
    CHECK(!isCandidate(PositionIterator(hiddenPosition)));

    // VisibleSelection's upper half: the VisiblePosition constructors are templates over deepEquivalent()/affinity(), a lone Position
    // canonicalises, the accessors and conversions are free functions, validation runs in VisibleSelectionLayout.
    VisiblePosition startVisible { start };
    VisiblePosition middleVisible { middle };
    VisibleSelection caret { startVisible };
    CHECK(caret.isCaret() && caret.start() == startVisible.deepEquivalent() && caret.affinity() == startVisible.affinity());
    CHECK(visibleStartOf(caret) == startVisible && visibleEndOf(caret) == startVisible);
    CHECK(VisibleSelection { start } == caret);
    VisibleSelection range { startVisible, middleVisible };
    CHECK(range.isRange() && range.start() == startVisible.deepEquivalent() && range.end() == middleVisible.deepEquivalent());
    // A range's ends are built with downstream / upstream affinity; VisiblePosition keeps upstream only where the position is at a line wrap,
    // so on one line both ends are downstream and equal to the positions built that way directly.
    CHECK(visibleStartOf(range) == VisiblePosition(range.start(), Affinity::Downstream) && visibleEndOf(range) == VisiblePosition(range.end(), Affinity::Upstream));
    CHECK(visibleStartOf(range).affinity() == Affinity::Downstream);
    CHECK(visibleBaseOf(range) == startVisible && visibleExtentOf(range) == middleVisible);
    auto visibleRange = visiblePositionRange(range);
    CHECK(visibleRange.start == visibleStartOf(range) && visibleRange.end == visibleEndOf(range) && !visibleRange.isNull());
    CHECK(!isAll(range, CanCrossEditingBoundary) && !isAll(caret, CanCrossEditingBoundary));
    VisibleSelection everything { startOfDocument(document.get()), endOfDocument(document.get()) };
    CHECK(everything.isRange() && isAll(everything, CanCrossEditingBoundary));
    VisibleSelection moved = range;
    moved.setExtent(VisiblePosition { Position { &helloText, 11 } });
    CHECK(moved.isRange() && moved.end().deprecatedEditingOffset() >= 11 && moved.start() == range.start());
    moved.setBase(VisiblePosition { Position { &helloText, 2 } });
    CHECK(moved.start().deprecatedEditingOffset() == 2);
    VisibleSelection word { startVisible, VisiblePosition { Position { &helloText, 5 } } };
    auto endBefore = word.end().deprecatedEditingOffset();
    appendTrailingWhitespace(word);
    CHECK(word.end().deprecatedEditingOffset() >= endBefore && word.start() == range.start());

    // HitTestRequest no longer reads a style: the free function reads the visibility the request asks for.
    HitTestRequest userRequest { HitTestSource::User };
    HitTestRequest scriptRequest { HitTestSource::Script };
    CHECK(isVisibleForStyle(userRequest, element("p1").renderer()->style()) && isVisibleForStyle(scriptRequest, element("p1").renderer()->style()));
    CHECK(!isVisibleForStyle(userRequest, element("vh").renderer()->style()) && !isVisibleForStyle(scriptRequest, element("vh").renderer()->style()));

    // Path (G6 P3): the implementation comes from the paint backend; geometry, hit testing, stroking, transforms and the Skia accessor agree.
    {
        CHECK(!paintBackend().createPlatformPathImpl()->isPathStream());
        Path rect;
        rect.addRect(FloatRect { 10, 10, 20, 20 });
        CHECK(rect.contains(FloatPoint { 15, 15 }) && !rect.contains(FloatPoint { 5, 5 }) && !rect.contains(FloatPoint { 35, 15 }));
        CHECK(rect.boundingRect() == FloatRect(10, 10, 20, 20));
        const Function<void(GraphicsContext&)> thick = [](GraphicsContext& context) { context.setStrokeThickness(4); };
        CHECK(rect.strokeContains(FloatPoint { 10, 20 }, thick) && !rect.strokeContains(FloatPoint { 20, 20 }, thick) && !rect.strokeContains(FloatPoint { 5, 5 }, thick));
        CHECK(rect.strokeBoundingRect(thick).contains(rect.boundingRect()) && rect.strokeBoundingRect(thick).width() > rect.boundingRect().width());
        auto* skia = skiaPlatformPath(rect);
        CHECK(skia && skia->getBounds().left() == 10 && skia->getBounds().top() == 10 && skia->getBounds().right() == 30 && skia->getBounds().bottom() == 30);
        CHECK(skiaPlatformPath(Path { }) != nullptr && skiaPlatformPath(Path { })->isEmpty());
        unsigned elements = 0;
        rect.applyElements([&](const PathElement&) { ++elements; });
        CHECK(elements >= 4);
        Path moved = rect;
        moved.transform(AffineTransform::makeTranslation(FloatSize { 100, 0 }));
        CHECK(moved.boundingRect() == FloatRect(110, 10, 20, 20) && moved.contains(FloatPoint { 115, 15 }) && !moved.contains(FloatPoint { 15, 15 }));
        CHECK(rect.boundingRect() == FloatRect(10, 10, 20, 20)); // the copy did not alias
        Path both = rect;
        both.addPath(moved, AffineTransform::makeTranslation(FloatSize { 0, 50 }));
        CHECK(both.contains(FloatPoint { 15, 15 }) && both.contains(FloatPoint { 115, 65 }) && !both.contains(FloatPoint { 115, 15 }));
        // A path built from several segments is a stream until a platform query converts it; the answers do not change.
        Vector<PathSegment> segments;
        segments.append(PathSegment { PathMoveTo { FloatPoint { 0, 0 } } });
        segments.append(PathSegment { PathLineTo { FloatPoint { 20, 0 } } });
        segments.append(PathSegment { PathLineTo { FloatPoint { 20, 20 } } });
        segments.append(PathSegment { PathLineTo { FloatPoint { 0, 20 } } });
        segments.append(PathSegment { PathCloseSubpath { } });
        Path stream { WTF::move(segments) };
        const Path& constStream = stream;
        CHECK(constStream.asImpl() && constStream.asImpl()->isPathStream());
        CHECK(stream.contains(FloatPoint { 10, 10 }) && !stream.contains(FloatPoint { 30, 10 }));
        CHECK(constStream.asImpl() && !constStream.asImpl()->isPathStream());
        CHECK(stream.boundingRect() == FloatRect(0, 0, 20, 20));
    }

    // Filter appliers (G6 P9): every effect has a software applier from the backend; the accelerated one exists exactly for the five effects
    // that had one (colour matrix, component transfer, drop shadow, gaussian blur, source graphic).
    {
        auto lightSource = DistantLightSource::create(0, 0);
        ComponentTransferFunction identity;
        Vector<Ref<FilterEffect>> all;
        Vector<bool> accelerated;
        auto add = [&](Ref<FilterEffect>&& effect, bool hasAccelerated) {
            all.append(WTF::move(effect));
            accelerated.append(hasAccelerated);
        };
        add(FEBlend::create(BlendMode::Multiply), false);
        add(FEColorMatrix::create(ColorMatrixType::FECOLORMATRIX_TYPE_SATURATE, Vector<float> { 0.5f }), true);
        add(FEComponentTransfer::create(identity, identity, identity, identity), true);
        add(FEComposite::create(CompositeOperationType::FECOMPOSITE_OPERATOR_OVER, 0, 0, 0, 0), false);
        add(FEComposite::create(CompositeOperationType::FECOMPOSITE_OPERATOR_ARITHMETIC, 1, 0, 0, 0), false);
        add(FEDisplacementMap::create(ChannelSelectorType::CHANNEL_R, ChannelSelectorType::CHANNEL_G, 5), false);
        add(FEDropShadow::create(2, 2, 3, 3, Color::black, 1), true);
        add(FEFlood::create(Color::black, 1), false);
        add(FEGaussianBlur::create(2, 2, EdgeModeType::None), true);
        add(FEGaussianBlur::create(2, 2, EdgeModeType::Duplicate), true);
        add(FEMerge::create(2), false);
        add(FEMorphology::create(MorphologyOperatorType::Dilate, 1, 1), false);
        add(FEOffset::create(3, 4), false);
        add(FETile::create(), false);
        add(FETurbulence::create(TurbulenceType::Turbulence, 0.1f, 0.1f, 2, 1, false), false);
        add(FEDiffuseLighting::create(Color::white, 1, 1, 1, 1, lightSource.copyRef()), false);
        add(FESpecularLighting::create(Color::white, 1, 1, 1, 1, 1, lightSource.copyRef()), false);
        add(SourceAlpha::create(), false);
        add(SourceGraphic::create(), true);
        for (size_t i = 0; i < all.size(); ++i) {
            CHECK(paintBackend().createFilterEffectApplier(all[i].get(), FilterRenderingMode::Software));
            CHECK(!!paintBackend().createFilterEffectApplier(all[i].get(), FilterRenderingMode::Accelerated) == accelerated[i]);
        }
    }

    // SVGTextContentElement::selectSubString no longer walks visible positions itself: the editing layer does (DocumentEditing::selectVisibleSteps).
    {
        static constexpr const char* svgURL = "http://app.test/g3-z2-svg";
        auto svgPage = engine.createPage("g3-z2-svg", 300, 100);
        CHECK(svgPage);
        CHECK(svgPage->loadHTML(R"HTML(<!doctype html><body style="margin:0"><svg width="200" height="50"><text id="st" x="0" y="20">Hello</text></svg>)HTML", svgURL));
        svgPage->layout();
        RefPtr<Document> svgDocument = findDocumentByURL(svgURL);
        CHECK(svgDocument);
        auto textElement = svgDocument->getElementById(AtomString("st"_s));
        auto* textContent = dynamicDowncast<SVGTextContentElement>(textElement.get());
        CHECK(textContent);
        CHECK(!textContent->selectSubString(1, 3).hasException());
        const VisibleSelection& selection = svgDocument->editing().selection();
        CHECK(selection.isRange());
        CHECK(selection.start().deprecatedEditingOffset() == 1 && selection.end().deprecatedEditingOffset() == 4);
        CHECK(selection.start().containerNode() == selection.end().containerNode() && selection.start().containerNode()->isTextNode());
        // out of range: the exception, and the selection is untouched
        CHECK(textContent->selectSubString(10, 1).hasException());
        CHECK(svgDocument->editing().selection().start().deprecatedEditingOffset() == 1);
        // a count past the end clamps to the text: 'ello' from 1
        CHECK(!textContent->selectSubString(1, 99).hasException());
        CHECK(svgDocument->editing().selection().end().deprecatedEditingOffset() == 5);
    }
    std::puts("G3 Z2 plumbing PASS: document accessors, Position/PositionIterator/VisibleSelection layout functions, HitTestRequest style, Path through the backend, filter appliers through the backend, SVG selectSubString through the editing layer");
}

// G3 Z2 (PR #61 fix round): the members of dom classes that the engine used to define above dom answer as before from their dom definitions (Document accessors, the form
// attributes, the highlight registry), a link element preloads through the link loading service (dom/LinkLoaderHandle.h), and the shape paths of SVG elements come from
// svg/SVGShapePath.cpp (the style-derived circle, ellipse and rect through the render layer) and equal the render layer's own pathFromGraphicsElement.
static void checkZ2FixRound(Margen::Engine& engine)
{
    using namespace WebCore;
    static constexpr const char* url = "http://app.test/g3-z2-fix";
    auto page = engine.createPage("g3-z2-fix", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><body style="margin:0">
        <link id="pl" rel="preload" as="style" href="data:text/css,p%7Bcolor:red%7D">
        <form id="f" action="  /go  " method="POST" enctype="multipart/form-data"></form>
        <svg width="200" height="100">
          <rect id="r" x="5" y="6" width="20" height="10"/>
          <circle id="c" cx="50" cy="40" r="5"/>
          <ellipse id="e" cx="80" cy="40" rx="8" ry="4"/>
          <line id="l" x1="1" y1="2" x2="11" y2="22"/>
          <polygon id="pg" points="0,0 10,0 10,10"/>
          <polyline id="pp" points="0,0 10,0 10,10"/>
          <path id="p" d="M0 0 L10 0 L10 10 z"/>
          <g id="g"/>
        </svg>)HTML", url));
    page->layout();
    RefPtr<Document> document = findDocumentByURL(url);
    CHECK(document);
    auto element = [&](const char* id) -> Element& {
        auto result = document->getElementById(AtomString(String::fromUTF8(id)));
        CHECK(result);
        Element* raw = result.get();
        return *raw;
    };

    // Document: the accessors that dom defines now (Document.cpp) agree with the layers behind them.
    ScriptExecutionContext& context = *document;
    CHECK(context.cssFontSelector() && context.cssFontSelector() == downcast<CSSFontSelector>(document->fontSelector()));
    CHECK(document->windowServices() && document->window() && document->window() == document->windowServices()->localDOMWindow());
    CHECK(!document->activeViewTransition());
    CHECK(&document->contentVisibilityDocumentState() == &document->contentVisibilityDocumentState());
    document->keyframesRuleDidChange("no-such-keyframes"_s);

    // FormSubmissionAttributes: the form element's attributes through html/FormSubmissionAttributes.cpp.
    {
        auto& form = downcast<HTMLFormElement>(element("f"));
        const auto& attributes = form.attributes();
        CHECK(attributes.action() == "/go"_s);
        CHECK(attributes.method() == FormSubmissionMethod::Post);
        CHECK(attributes.encodingType() == "multipart/form-data"_s && attributes.isMultiPartForm());
        FormSubmissionAttributes loose;
        loose.parseAction("\t x \n"_s);
        loose.updateEncodingType("TEXT/PLAIN"_s);
        CHECK(loose.action() == "x"_s && loose.encodingType() == "text/plain"_s && !loose.isMultiPartForm());
        loose.updateEncodingType("anything"_s);
        CHECK(loose.encodingType() == "application/x-www-form-urlencoded"_s);
        loose.updateMethodType("Dialog"_s);
        CHECK(loose.method() == FormSubmissionMethod::Dialog && FormSubmissionAttributes::methodString(loose.method()) == "dialog"_s);
        loose.updateMethodType("nope"_s);
        CHECK(loose.method() == FormSubmissionMethod::Get && FormSubmissionAttributes::methodString(FormSubmissionMethod::Post) == "post"_s);
    }

    // HighlightRegistry::clear empties the registry and every highlight it held.
    {
        Ref range = WebCore::Range::create(*document);
        Ref highlight = Highlight::create({ std::ref<AbstractRange>(range.get()) });
        auto& registry = document->highlightRegistry();
        registry.set("g3-z2"_s, highlight.copyRef());
        CHECK(!registry.isEmpty() && registry.highlightNames().size() == 1 && highlight->highlightRanges().size() == 1);
        registry.clear();
        CHECK(registry.isEmpty() && registry.highlightNames().isEmpty() && highlight->highlightRanges().isEmpty());
    }

    // The link element preloads through the link loading service the engine registered; cancelLoad on its handle is harmless.
    {
        CHECK(document->cachedResourceLoader().isPreloaded("data:text/css,p%7Bcolor:red%7D"_s));
        auto handle = DOMLayerRegistry::linkLoading().createLinkLoader(downcast<HTMLLinkElement>(element("pl")));
        CHECK(handle);
        handle->cancelLoad();
    }

    // Shape paths: the svg-side function and the render layer's agree, and give the geometry of each shape.
    {
        struct Shape { const char* id; FloatRect bounds; };
        const Shape shapes[] = {
            { "r", FloatRect(5, 6, 20, 10) }, { "c", FloatRect(45, 35, 10, 10) }, { "e", FloatRect(72, 36, 16, 8) }, { "l", FloatRect(1, 2, 10, 20) },
            { "pg", FloatRect(0, 0, 10, 10) }, { "pp", FloatRect(0, 0, 10, 10) }, { "p", FloatRect(0, 0, 10, 10) },
        };
        for (auto& shape : shapes) {
            auto& svgElement = downcast<SVGElement>(element(shape.id));
            Path viaSVG = shapeElementPath(svgElement);
            Path viaRender = pathFromGraphicsElement(svgElement);
            CHECK(viaSVG.boundingRect() == shape.bounds);
            CHECK(viaRender.boundingRect() == shape.bounds);
        }
        auto& group = downcast<SVGElement>(element("g"));
        CHECK(shapeElementPath(group).isEmpty() && pathFromGraphicsElement(group).isEmpty());
        // circle, ellipse and rect are the renderer's style: through the render layer, and the same function that RenderSVGShape uses
        CHECK(DOMLayerRegistry::render().svg().styledShapePath(downcast<SVGElement>(element("c"))).boundingRect() == FloatRect(45, 35, 10, 10));
        CHECK(DOMLayerRegistry::render().svg().styledShapePath(downcast<SVGElement>(element("p"))).isEmpty());
    }
    std::puts("G3 Z2 fix-round plumbing PASS: Document accessors, form attributes, highlight registry, link loading service, shape paths");
}

// G3 Z2 (L2): a consumer without a rasteriser (the isolated crates' tests) has paths and filter effects without installing a paint backend, and nothing reaches paintBackend()'s
// abort: with no backend installed, and with the null one, a path is a PathStream and answers like the null backend's path (geometry from the stream, no platform hit testing,
// the stroke bounds are the geometric ones), a filter effect has no applier; with the Skia backend back the same path answers through Skia.
static void checkNoRasteriser()
{
    using namespace WebCore;
    auto saved = uninstallPaintBackendForTesting();
    CHECK(saved);
    const Function<void(GraphicsContext&)> thick = [](GraphicsContext& context) { context.setStrokeThickness(4); };
    auto checkPathsAndFilters = [&] {
        CHECK(createBackendPathImpl()->isPathStream());
        Path rect;
        rect.addRect(FloatRect { 10, 10, 20, 20 });
        CHECK(rect.boundingRect() == FloatRect(10, 10, 20, 20));
        CHECK(!rect.contains(FloatPoint { 15, 15 }) && !rect.contains(FloatPoint { 5, 5 }));
        CHECK(!rect.strokeContains(FloatPoint { 10, 20 }, thick));
        CHECK(rect.strokeBoundingRect(thick) == rect.boundingRect());
        const Path& constRect = rect;
        CHECK(constRect.asImpl() && constRect.asImpl()->isPathStream());
        // A polygon of move/line segments is a stream the stream itself can express as elements, transform and combine; rect, arc and curve segments need a platform path
        // for that (so without a rasteriser they keep their bounds but are not decomposed), which is what the null backend always answered.
        Path triangle;
        triangle.moveTo(FloatPoint { 10, 10 });
        triangle.addLineTo(FloatPoint { 30, 10 });
        triangle.addLineTo(FloatPoint { 30, 30 });
        triangle.closeSubpath();
        unsigned elements = 0;
        triangle.applyElements([&](const PathElement&) { ++elements; });
        CHECK(elements == 4);
        CHECK(!triangle.contains(FloatPoint { 25, 15 }) && triangle.boundingRect() == FloatRect(10, 10, 20, 20));
        CHECK(!triangle.strokeContains(FloatPoint { 20, 10 }, thick) && triangle.strokeBoundingRect(thick) == triangle.boundingRect());
        Path moved = triangle;
        moved.transform(AffineTransform::makeTranslation(FloatSize { 100, 0 }));
        CHECK(moved.boundingRect() == FloatRect(110, 10, 20, 20) && triangle.boundingRect() == FloatRect(10, 10, 20, 20));
        Path both = triangle;
        both.addPath(moved, AffineTransform::makeTranslation(FloatSize { 0, 50 }));
        CHECK(both.boundingRect() == FloatRect(10, 10, 120, 70));
        auto flood = FEFlood::create(Color::black, 1);
        CHECK(!createBackendFilterEffectApplier(flood.get(), FilterRenderingMode::Software));
        CHECK(!createBackendFilterEffectApplier(flood.get(), FilterRenderingMode::Accelerated));
    };
    checkPathsAndFilters(); // no backend installed
    installNullPaintBackend();
    checkPathsAndFilters(); // the null backend
    CHECK(uninstallPaintBackendForTesting());
    installPaintBackend(WTF::move(saved));
    Path rect;
    rect.addRect(FloatRect { 10, 10, 20, 20 });
    CHECK(rect.contains(FloatPoint { 15, 15 }) && !rect.contains(FloatPoint { 5, 5 }));
    CHECK(!createBackendPathImpl()->isPathStream());
    auto skiaFlood = FEFlood::create(Color::black, 1);
    CHECK(createBackendFilterEffectApplier(skiaFlood.get(), FilterRenderingMode::Software));
    std::puts("G3 Z2 no-rasteriser plumbing PASS: paths and filter effects without a paint backend, with the null backend, and with Skia");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkLayersBeforeAnyPage();
    checkStyleLayer(*engine);
    checkNodeLayer(*engine);
    checkD3Layers(*engine);
    checkFormControlLayer(*engine);
    checkDOMServices(*engine);
    checkDocumentLayer(*engine);
    checkResourceLoadDriver(*engine);
    checkHtmlLayer(*engine);
    checkInputElementsLayer(*engine);
    checkEditingLayer(*engine);
    checkClosingLayer(*engine);
    checkZ2Layer(*engine);
    checkZ2FixRound(*engine);
    checkNoRasteriser();
    checkSVGLayoutBoundingBoxes(*engine, false);
    checkSVGLayoutBoundingBoxes(*engine, true);
    checkSVGRendererLayer(*engine, false);
    checkSVGRendererLayer(*engine, true);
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
    CHECK(document->axSink() == static_cast<WebCore::AXNotificationSink*>(WebCore::existingAXObjectCache(*document)));
    CHECK(document->ensureAXSink() == static_cast<WebCore::AXNotificationSink*>(WebCore::ensureAXObjectCache(*document)));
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
