// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Internal G1 service parity and lifetime checks. Build/run margen_g1_plumbing.
// Legacy accessors intentionally serve as the parity oracle during P1-P8.

#include "config.h"
#include "ResizeObservation.h"
#include "ResizeObserverBoxOptions.h"
#include "StyleZoomPrimitivesInlines.h"
#include "IntersectionObserver.h"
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
#include "AttributeChangeInvalidation.h"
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
#include "DocumentExtension.h"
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
#include "SimpleRange.h"
#include "WindowServices.h"
#include <WebCore/LocalFrameViewBase.h>
#include <WebCore/Range.h>
#include "DocumentInlines.h"
#include "ElementData.h"
#include "ElementRendererKind.h"
#include "ElementRendererUpdate.h"
#include "HTMLAreaElement.h"
#include "HTMLFrameOwnerElement.h"
#include "HTMLHeadElement.h"
#include "HTMLImageElement.h"
#include "HTMLOListElement.h"
#include "HTMLTableCellElement.h"
#include "RenderElementInlines.h"
#include "RenderImage.h"
#include "RenderLineBreak.h"
#include "RenderListItem.h"
#include "RenderTable.h"
#include "RenderTableCell.h"
#include "RenderTableCol.h"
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
#include "StyleDOMServices.h"
#include "StyleDocumentScope.h"
#include "TreeScopeStyleSheets.h"
#include "UserActionElementSet.h"
#include <array>
#include <WebCore/RenderObject.h>
#include <WebCore/SVGElement.h>
#include <WebCore/Settings.h>
#include <cstdio>
#include <optional>
#include <string>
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
    CHECK(box.renderer() && inner.renderer() && boxText && boxText->renderer() && document->renderView());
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
    CHECK(&document->treeScope().styleSheets() == static_cast<TreeScopeStyleSheets*>(&document->styleScope()));
    CHECK(&box.treeScope().styleSheets() == &document->treeScope().styleSheets());
    CHECK(&Style::Scope::forNode(box) == &document->styleScope());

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
    CHECK(static_cast<RenderDocumentExtension*>(render)->renderView.get() == document->renderView());
    CHECK(&static_cast<StyleDocumentExtension*>(style)->scope == &document->styleScope());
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
        weakScope = isolated->styleScope();
        CHECK(weakScope);
        isolated->stopActiveDOMObjects();
    }
    CHECK(!weakScope);
    CHECK(!weakFontSelector);
    // Detaching the page destroys the view at destroyRenderTree, while the retained
    // Document keeps its extension slots and driver until Document destruction.
    SingleThreadWeakPtr<RenderObject> weakView { document->renderView() };
    CHECK(weakView);
    page = nullptr;
    CHECK(!weakView);
    CHECK(!document->renderView());
    CHECK(document->extension(DocumentExtensionSlot::Render) == render);
    CHECK(document->extension(DocumentExtensionSlot::Style) == style);
    CHECK(&DOMLayerRegistry::style().updateDriver(*document) == &driver);
    CHECK(!driver.needsLayout());
    std::puts("D1 plumbing PASS: extension ownership, lazy animation resolvers, stable update driver, style lifetime");
}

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
        static_cast<Element&>(area).setFocus(true, FocusVisibility::Visible);
        static_cast<Element&>(area).setFocus(false, FocusVisibility::Visible);

        // The cached image sizes: the layer passes the element's renderer to the image like the members did.
        for (auto* image : { &img, &mapped }) {
            CachedImage* cachedImage = image->cachedImage();
            CHECK(cachedImage);
            CHECK(queries.imageSizeForElement(*image, *cachedImage, 2) == cachedImage->imageSizeForRenderer(image->renderer(), 2));
            CHECK(queries.unclampedIntrinsicImageSizeForElement(*image, *cachedImage, 0.5f) == cachedImage->unclampedImageSizeForRenderer(image->renderer(), 1.0f, CachedImage::IntrinsicSize, 0.5f));
            CHECK(image->naturalWidth() == cachedImage->unclampedImageSizeForRenderer(image->renderer(), 1.0f, CachedImage::IntrinsicSize, image->imageDevicePixelRatio()).width().toUnsigned());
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

    // The frame owner finds its renderer without the render tree headers (Margen has no subframes: if the element is not a frame
    // owner there is nothing to compare).
    if (auto* frame = dynamicDowncast<HTMLFrameOwnerElement>(element("frame")))
        CHECK(frame->renderWidget() == dynamicDowncast<RenderWidget>(frame->renderer()));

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

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkStyleLayer(*engine);
    checkNodeLayer(*engine);
    checkDOMServices(*engine);
    checkDocumentLayer(*engine);
    checkHtmlLayer(*engine);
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
