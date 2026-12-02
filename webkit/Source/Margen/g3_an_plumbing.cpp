// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Internal G3 AN check: the animation layer (DocumentAnimationLayer) and the document and element animation
// extensions behave as the Document, Element and ShadowRoot code they replace. The legacy accessors serve as the
// parity oracle until D1 and N1 switch the callers. Build and run margen_g3_an_plumbing.

#include "config.h"
#include "margen/margen.h"
#include "DOMAnimationLayer.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentAnimationExtension.h"
#include "DocumentInlines.h"
#include "DocumentTimeline.h"
#include "AnimationTimelinesController.h"
#include "ElementInlines.h"
#include "GetAnimationsOptions.h"
#include "HTMLElement.h"
#include "HTMLNames.h"
#include "KeyframeEffectStack.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "PseudoElementIdentifier.h"
#include "ScrollTimeline.h"
#include "ShadowRoot.h"
#include "ShadowRootInit.h"
#include "StyleOriginatedTimelinesController.h"
#include "WebAnimation.h"
#include <cstdio>
#include <cstdlib>
#include <optional>
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)

using namespace WebCore;

static bool sameAnimations(const Vector<Ref<WebAnimation>>& a, const Vector<Ref<WebAnimation>>& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i].ptr() != b[i].ptr())
            return false;
    }
    return true;
}

static size_t relevantAnimationCount(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier = { })
{
    size_t count = 0;
    if (auto* animations = element.animations(pseudoElementIdentifier)) {
        for (auto& animation : *animations)
            count += animation->isRelevant();
    }
    return count;
}

static Document* documentForURL(const char* url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url)) {
            CHECK(!result);
            result = frame->document();
        }
    });
    return result;
}

// The document and element resolvers are installed once, at the end: they redirect every operation to extensions
// this check owns.
static DocumentAnimationExtension* resolvedDocumentExtension;
static Document* resolvedDocument;
static ElementAnimationExtension* resolvedElementExtension;
static const Element* resolvedElement;

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("g3-an-plumbing", 320, 240);
    CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>"
        "@keyframes pulse { from { opacity: .2 } to { opacity: .8 } }"
        "#a, #b, #nested { animation: pulse 1s infinite }"
        "#box { animation: pulse 3s infinite }"
        "#pop { animation: pulse 2s infinite }"
        "#pop::backdrop { background: red; animation: pulse 2s infinite }"
        "</style><div id='a'></div><div id='b'></div><div id='box'><div id='nested'></div></div><div id='host'></div>"
        "<div id='pop' popover>popover</div>", "http://app.test/g3-an"));
    page->layout();
    RefPtr document = documentForURL("http://app.test/g3-an");
    CHECK(document);

    // Registration: Page::Page ran registerEngineDOMLayers().
    auto& layer = DOMLayerRegistry::animation();
    CHECK(&layer == static_cast<DOMAnimationLayer*>(&DocumentAnimationLayer::singleton()));

    RefPtr a = document->getElementById(AtomString("a"_s));
    RefPtr b = document->getElementById(AtomString("b"_s));
    RefPtr box = document->getElementById(AtomString("box"_s));
    RefPtr nested = document->getElementById(AtomString("nested"_s));
    RefPtr host = document->getElementById(AtomString("host"_s));
    RefPtr pop = document->getElementById(AtomString("pop"_s));
    CHECK(a && b && box && nested && host && pop);

    // document.timeline.
    CHECK(layer.timeline(*document) == &document->timeline());
    CHECK(layer.timeline(*document) == document->existingTimeline());

    // document.getAnimations(): same animations in the same order as Document::getAnimations.
    auto documentAnimations = layer.getAnimations(*document);
    CHECK(documentAnimations.size() >= 4);
    CHECK(sameAnimations(documentAnimations, document->getAnimations()));

    // element.getAnimations(), with and without the subtree option.
    for (auto& element : { a, b, box, nested }) {
        CHECK(sameAnimations(layer.getAnimations(*element, std::nullopt), element->getAnimations(std::nullopt)));
        CHECK(sameAnimations(layer.getAnimations(*element, GetAnimationsOptions { false }), element->getAnimations(GetAnimationsOptions { false })));
        CHECK(sameAnimations(layer.getAnimations(*element, GetAnimationsOptions { true }), element->getAnimations(GetAnimationsOptions { true })));
    }
    CHECK(layer.getAnimations(*a, std::nullopt).size() == 1);
    CHECK(layer.getAnimations(*box, std::nullopt).size() == 1);
    CHECK(layer.getAnimations(*box, GetAnimationsOptions { true }).size() == 2);
    CHECK(layer.getAnimations(*host, GetAnimationsOptions { true }).isEmpty());

    // shadowRoot.getAnimations(): only the animations inside that shadow tree, and none of them in the
    // document's list.
    ShadowRootInit shadowRootInit { };
    shadowRootInit.mode = ShadowRootMode::Open;
    auto shadowRoot = host->attachShadow(shadowRootInit);
    CHECK(!shadowRoot.hasException());
    Ref root = shadowRoot.releaseReturnValue();
    Ref shadowStyle = document->createElement(HTMLNames::styleTag, false);
    CHECK(!shadowStyle->setTextContent(String::fromUTF8("@keyframes shadowPulse { from { opacity: .1 } to { opacity: .9 } } #inner { animation: shadowPulse 1s infinite }")).hasException());
    Ref inner = document->createElement(HTMLNames::divTag, false);
    inner->setIdAttribute(AtomString("inner"_s));
    CHECK(!root->appendChild(shadowStyle).hasException());
    CHECK(!root->appendChild(inner).hasException());
    page->layout();
    auto shadowAnimations = layer.getAnimations(root.get());
    CHECK(shadowAnimations.size() == 1);
    CHECK(sameAnimations(shadowAnimations, root->getAnimations()));
    CHECK(layer.getAnimations(*document).size() == documentAnimations.size());
    CHECK(sameAnimations(layer.getAnimations(*document), documentAnimations));

    // Document::keyframesRuleDidChange(name): the matching animations' owners are flagged for a keyframes update.
    CHECK(a->hasKeyframeEffects({ }));
    a->cssAnimationsDidUpdate({ });
    b->cssAnimationsDidUpdate({ });
    CHECK(!a->hasPendingKeyframesUpdate({ }));
    layer.keyframesRuleDidChange(*document, String::fromUTF8("other"));
    CHECK(!a->hasPendingKeyframesUpdate({ }));
    layer.keyframesRuleDidChange(*document, String::fromUTF8("pulse"));
    CHECK(a->hasPendingKeyframesUpdate({ }));
    CHECK(b->hasPendingKeyframesUpdate({ }));
    a->cssAnimationsDidUpdate({ });
    b->cssAnimationsDidUpdate({ });
    document->keyframesRuleDidChange(String::fromUTF8("pulse"));
    CHECK(a->hasPendingKeyframesUpdate({ }));
    CHECK(b->hasPendingKeyframesUpdate({ }));
    a->cssAnimationsDidUpdate({ });
    b->cssAnimationsDidUpdate({ });

    // Content visibility: revealing a subtree only re-evaluates the timing of its animations; nothing is cancelled.
    layer.contentVisibilityDidRevealSubtree(*box);
    layer.contentVisibilityDidRevealSubtree(*document->documentElement());
    CHECK(sameAnimations(layer.getAnimations(*document), documentAnimations));

    // Element removal: the style-originated animations of the element are cancelled (idle, no longer relevant),
    // exactly as when the element leaves the tree through Element::removedFromAncestor.
    CHECK(relevantAnimationCount(*a) == 1 && relevantAnimationCount(*b) == 1 && relevantAnimationCount(*box) == 1);
    auto bAnimations = layer.getAnimations(*b, std::nullopt);
    CHECK(bAnimations.size() == 1);
    layer.elementWasRemoved(*a);
    CHECK(relevantAnimationCount(*a) == 0);
    CHECK(relevantAnimationCount(*b) == 1 && relevantAnimationCount(*box) == 1);
    CHECK(!b->remove().hasException());
    CHECK(relevantAnimationCount(*b) == 0);
    CHECK(relevantAnimationCount(*box) == 1);
    CHECK(!bAnimations[0]->isRelevant());
    for (auto& animation : layer.getAnimations(*document))
        CHECK(animation.ptr() != bAnimations[0].ptr());

    // Top layer: the backdrops animations are cancelled by cancelBackdropAnimations, the elements own are not.
    const std::optional<Style::PseudoElementIdentifier> backdrop { Style::PseudoElementIdentifier { PseudoElementType::Backdrop } };
    CHECK(!downcast<HTMLElement>(*pop).showPopover({ }).hasException());
    page->layout();
    CHECK(relevantAnimationCount(*pop) == 1);
    CHECK(relevantAnimationCount(*pop, backdrop) == 1);
    layer.cancelBackdropAnimations(*box); // no backdrop renderer: nothing happens
    CHECK(relevantAnimationCount(*box) == 1);
    CHECK(relevantAnimationCount(*pop, backdrop) == 1);
    layer.cancelBackdropAnimations(*pop);
    CHECK(relevantAnimationCount(*pop, backdrop) == 0);
    CHECK(relevantAnimationCount(*pop) == 1);

    // The document extension: lazy creation as Document does it, teardown in Document's order.
    auto extensionBase = layer.createDocumentExtension(*document);
    CHECK(extensionBase);
    auto* extension = static_cast<DocumentAnimationExtension*>(extensionBase.get());
    CHECK(!extension->existingTimeline());
    CHECK(!extension->timelinesController());
    CHECK(!extension->styleOriginatedTimelinesController());
    CHECK(!extension->hasProgressBasedScrollDrivenAnimation());
    auto& timeline = extension->timeline();
    CHECK(extension->existingTimeline() == &timeline);
    CHECK(&timeline != document->existingTimeline());
    CHECK(&extension->timeline() == &timeline);
    auto& controller = extension->ensureTimelinesController();
    CHECK(extension->timelinesController() == &controller);
    CHECK(&extension->ensureTimelinesController() == &controller);
    auto& styleController = extension->ensureStyleOriginatedTimelinesController();
    CHECK(extension->styleOriginatedTimelinesController() == &styleController);
    CHECK(&extension->ensureStyleOriginatedTimelinesController() == &styleController);
    extension->documentDidResolveStyle();

    // The element extension: one ElementAnimationRareData per pseudo-element identifier.
    auto elementExtensionBase = layer.createElementExtension(*a);
    CHECK(elementExtensionBase);
    auto* elementExtension = static_cast<ElementAnimationExtension*>(elementExtensionBase.get());
    CHECK(!elementExtension->hasAnimationRareData());
    CHECK(!elementExtension->animationRareData({ }));
    auto& plain = elementExtension->ensureAnimationRareData({ });
    CHECK(elementExtension->hasAnimationRareData());
    CHECK(elementExtension->animationRareData({ }) == &plain);
    CHECK(&elementExtension->ensureAnimationRareData({ }) == &plain);
    auto& backdropData = elementExtension->ensureAnimationRareData(backdrop);
    CHECK(&backdropData != &plain);
    CHECK(elementExtension->animationRareData(backdrop) == &backdropData);
    CHECK(!plain.keyframeEffectStack());
    plain.ensureKeyframeEffectStack();
    CHECK(plain.keyframeEffectStack());
    elementExtensionBase = nullptr;

    // With resolvers installed (D1, N1) the operations use the extensions instead of the Document and Element
    // members. The document and the element resolve to extensions of this check; everything else is unchanged.
    DocumentAnimationExtension::setResolver([](Document& resolving) -> DocumentAnimationExtension* {
        return &resolving == resolvedDocument ? resolvedDocumentExtension : nullptr;
    });
    ElementAnimationExtension::setResolver([](const Element& resolving) -> ElementAnimationExtension* {
        return &resolving == resolvedElement ? resolvedElementExtension : nullptr;
    });
    resolvedDocument = document.get();
    resolvedDocumentExtension = extension;
    CHECK(DocumentAnimationExtension::resolve(*document) == extension);
    CHECK(layer.timeline(*document) == &timeline);
    CHECK(DocumentAnimationExtension::existingTimeline(*document) == &timeline);
    CHECK(DocumentAnimationExtension::timelinesController(*document) == &controller);
    CHECK(DocumentAnimationExtension::styleOriginatedTimelinesController(*document) == &styleController);
    layer.documentDidResolveStyle(*document);
    // Document::timeline() is still Document's own timeline; the extension's is a separate object until D1 moves it.
    CHECK(&document->timeline() != &timeline);

    resolvedElement = box.get();
    resolvedElementExtension = static_cast<ElementAnimationExtension*>(layer.createElementExtension(*box).release());
    // The resolved extension has no animation data, so the element's own list is empty through the layer even
    // though the element still has the animation in its Element members.
    CHECK(layer.getAnimations(*box, std::nullopt).isEmpty());
    // An element that does not resolve keeps using its own Element accessors.
    CHECK(layer.getAnimations(*nested, std::nullopt).size() == 1);
    delete resolvedElementExtension;
    resolvedElementExtension = nullptr;
    resolvedElement = nullptr;

    // Teardown order: the controller detaches, then the timeline is released.
    layer.detachFromDocument(*document);
    CHECK(!extension->existingTimeline());
    CHECK(extension->timelinesController() == &controller);
    resolvedDocument = nullptr;
    resolvedDocumentExtension = nullptr;

    std::fprintf(stdout, "g3-an plumbing OK\n");
    return 0;
}
