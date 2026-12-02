// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
// Internal G3 AN check: the animation layer (DocumentAnimationLayer) and the document and element animation
// extensions behave as the Document, Element and ShadowRoot code they replace. The legacy accessors serve as the
// parity oracle until D1 and N1 switch the callers. Build and run margen_g3_an_plumbing.

#include "config.h"
#include "margen/margen.h"
#include "DOMAnimationLayer.h"
#include "AnimationTimeline.h"
#include "CSSAnimation.h"
#include "ContentVisibilityDocumentState.h"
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
#include "KeyframeEffect.h"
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
static std::unique_ptr<DocumentExtension> lazyDocumentExtension;
static unsigned documentEnsures;

// Observe the actual virtual timing notifications without adding test hooks to production code.
class TimingProbeTimeline final : public AnimationTimeline {
public:
    static Ref<TimingProbeTimeline> create() { return adoptRef(*new TimingProbeTimeline); }
    void animationTimingDidChange(WebAnimation& animation) final
    {
        notifications.append(&animation);
        AnimationTimeline::animationTimingDidChange(animation);
    }
    Vector<WebAnimation*> notifications;
};

// A controller-registered timeline observes the state DURING detach, before the owning reference is released.
class DetachProbeTimeline final : public AnimationTimeline {
public:
    static Ref<DetachProbeTimeline> create(DocumentAnimationExtension& extension)
    {
        return adoptRef(*new DetachProbeTimeline(extension));
    }
    void detachFromDocument() final
    {
        CHECK(extension.existingTimeline());
        didDetachBeforeRelease = true;
        AnimationTimeline::detachFromDocument();
    }
    bool didDetachBeforeRelease { false };
private:
    explicit DetachProbeTimeline(DocumentAnimationExtension& extension) : extension(extension) { }
    DocumentAnimationExtension& extension;
};

static void checkStyleResolution(DOMAnimationLayer& layer, Document& document, StyleOriginatedTimelinesController& controller, CSSAnimation& animation)
{
    // The animation names an unavailable timeline. Attachment is deferred until style resolution, which must
    // replace this sentinel document timeline with null. Compare the layer operation with the controller body.
    controller.attachAnimation(animation);
    CHECK(controller.isPendingTimelineAttachment(animation));
    animation.setTimeline(&DocumentAnimationExtension::timeline(document));
    CHECK(animation.timeline());
    layer.documentDidResolveStyle(document);
    CHECK(!animation.timeline());
    animation.setTimeline(&DocumentAnimationExtension::timeline(document));
    controller.documentDidResolveStyle();
    CHECK(!animation.timeline());
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("g3-an-plumbing", 320, 240);
    CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>"
        "@keyframes pulse { from { opacity: .2 } to { opacity: .8 } }"
        "#a, #b, #nested { animation: pulse 1s infinite }"
        "#named { animation: pulse 1s infinite; animation-timeline: --missing }"
        "#box { animation: pulse 3s infinite }"
        "#pop { animation: pulse 2s infinite }"
        "#pop::backdrop { background: red; animation: pulse 2s infinite }"
        "</style><div id='a'></div><div id='b'></div><div id='box'><div id='nested'></div></div><div id='host'></div>"
        "<div id='named'></div><div id='pop' popover>popover</div>", "http://app.test/g3-an"));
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

    RefPtr named = document->getElementById(AtomString("named"_s));
    CHECK(named);
    // An unresolved animation-timeline has no relevant animation yet, but markup retains its CSSAnimation.
    auto& namedAnimations = named->animationsCreatedByMarkup({ });
    CHECK(namedAnimations.size() == 1);
    Ref namedAnimation = namedAnimations.begin()->get();
    checkStyleResolution(layer, *document, document->ensureStyleOriginatedTimelinesController(), namedAnimation);

    // Compare the layer with the real hidden-to-visible content-visibility entry point on the same fixtures.
    // Separate timelines make an accidental notification outside the subtree observable too.
    auto boxAnimations = layer.getAnimations(*box, GetAnimationsOptions { true });
    auto outsideAnimations = layer.getAnimations(*b, std::nullopt);
    auto nestedAnimations = layer.getAnimations(*nested, std::nullopt);
    CHECK(nestedAnimations.size() == 1);
    Ref probe = TimingProbeTimeline::create();
    Ref outsideProbe = TimingProbeTimeline::create();
    for (auto& animation : boxAnimations)
        animation->setTimeline(probe.ptr());
    outsideAnimations[0]->setTimeline(outsideProbe.ptr());
    box->setAttribute(HTMLNames::styleAttr, AtomString("content-visibility:hidden"_s));
    probe->notifications.clear();
    outsideProbe->notifications.clear();
    ContentVisibilityDocumentState::updateAnimations(*box, IsSkippedContent::No, IsSkippedContent::Yes);
    CHECK(probe->notifications.isEmpty());
    ContentVisibilityDocumentState::updateAnimations(*box, IsSkippedContent::Yes, IsSkippedContent::Yes);
    CHECK(probe->notifications.isEmpty());
    box->setAttribute(HTMLNames::styleAttr, AtomString("content-visibility:visible"_s));
    ContentVisibilityDocumentState::updateAnimations(*box, IsSkippedContent::Yes, IsSkippedContent::No);
    // The content-visibility root itself is not skipped: only strict shadow-including descendants are notified.
    CHECK(probe->notifications.size() == 1);
    CHECK(probe->notifications[0] == nestedAnimations[0].ptr());
    CHECK(outsideProbe->notifications.isEmpty());
    auto originalNotifications = probe->notifications;
    probe->notifications.clear();
    layer.contentVisibilityDidRevealSubtree(*box);
    CHECK(probe->notifications == originalNotifications);
    CHECK(outsideProbe->notifications.isEmpty());
    for (auto& animation : boxAnimations)
        animation->setTimeline(&document->timeline());
    outsideAnimations[0]->setTimeline(&document->timeline());
    CHECK(sameAnimations(layer.getAnimations(*document), documentAnimations));

    // Compare both removal routes on the SAME element, resetting it with removal/reinsertion and layout.
    CHECK(relevantAnimationCount(*a) == 1 && relevantAnimationCount(*b) == 1 && relevantAnimationCount(*box) == 1);
    RefPtr parent = a->parentNode();
    auto aAnimations = layer.getAnimations(*a, std::nullopt);
    layer.elementWasRemoved(*a);
    CHECK(relevantAnimationCount(*a) == 0);
    CHECK(!aAnimations[0]->isRelevant());
    auto layerPlayState = aAnimations[0]->playState();
    CHECK(!a->remove().hasException());
    CHECK(!parent->appendChild(*a).hasException());
    page->layout();
    CHECK(relevantAnimationCount(*a) == 1);
    aAnimations = layer.getAnimations(*a, std::nullopt);
    CHECK(!a->remove().hasException());
    CHECK(relevantAnimationCount(*a) == 0);
    CHECK(!aAnimations[0]->isRelevant());
    CHECK(aAnimations[0]->playState() == layerPlayState);
    CHECK(relevantAnimationCount(*b) == 1 && relevantAnimationCount(*box) == 1);

    // Exercise the no-resolver teardown on a throwaway document and its real controller.
    auto throwaway = engine->createPage("g3-an-detach", 100, 100);
    CHECK(throwaway && throwaway->loadHTML("<div>detach</div>", "http://app.test/g3-an-detach"));
    RefPtr throwawayDocument = documentForURL("http://app.test/g3-an-detach");
    CHECK(throwawayDocument);
    Ref throwawayTimeline = throwawayDocument->timeline();
    CHECK(throwawayTimeline->document() == throwawayDocument.get());
    CHECK(throwawayDocument->timelinesController());
    layer.detachFromDocument(*throwawayDocument);
    CHECK(!throwawayTimeline->document());
    CHECK(throwawayDocument->existingTimeline() == throwawayTimeline.ptr()); // Document still owns release.
    throwaway = nullptr;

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
    DocumentAnimationExtension::setResolvers([](Document& resolving) -> DocumentAnimationExtension* {
        return &resolving == resolvedDocument ? resolvedDocumentExtension : nullptr;
    }, [](Document& resolving) -> DocumentAnimationExtension* {
        CHECK(&resolving == resolvedDocument);
        ++documentEnsures;
        if (!resolvedDocumentExtension) {
            lazyDocumentExtension = DocumentAnimationLayer::singleton().createDocumentExtension(resolving);
            resolvedDocumentExtension = static_cast<DocumentAnimationExtension*>(lazyDocumentExtension.get());
        }
        return resolvedDocumentExtension;
    });
    ElementAnimationExtension::setResolver([](const Element& resolving) -> ElementAnimationExtension* {
        return &resolving == resolvedElement ? resolvedElementExtension : nullptr;
    });
    resolvedDocument = document.get();
    // Installed resolvers, no slot: queries see null even though Document has legacy state.
    CHECK(document->existingTimeline() && document->timelinesController() && document->styleOriginatedTimelinesController());
    CHECK(!DocumentAnimationExtension::existingTimeline(*document));
    CHECK(!DocumentAnimationExtension::timelinesController(*document));
    CHECK(!DocumentAnimationExtension::styleOriginatedTimelinesController(*document));
    layer.documentDidResolveStyle(*document);
    layer.detachFromDocument(*document);
    CHECK(document->existingTimeline()->document() == document.get());
    CHECK(!documentEnsures);
    // The ensuring operation creates a missing slot and the constructor registers with THAT slot's controller.
    RefPtr lazyTimeline = layer.timeline(*document);
    CHECK(lazyDocumentExtension && documentEnsures);
    auto* lazyExtension = resolvedDocumentExtension;
    auto* lazyController = lazyExtension->timelinesController();
    CHECK(lazyController);
    CHECK(static_cast<AnimationTimeline&>(*lazyTimeline).controller() == lazyController);
    lazyController->suspendAnimations();
    CHECK(lazyTimeline->animationsAreSuspended());
    lazyController->resumeAnimations();
    CHECK(!lazyTimeline->animationsAreSuspended());
    layer.detachFromDocument(*document);
    CHECK(!lazyTimeline->document());
    lazyDocumentExtension = nullptr;
    lazyTimeline = nullptr;
    resolvedDocumentExtension = extension;
    auto& timeline = DocumentAnimationExtension::timeline(*document);
    CHECK(extension->existingTimeline() == &timeline);
    CHECK(&timeline != document->existingTimeline());
    CHECK(&extension->timeline() == &timeline);
    auto& controller = DocumentAnimationExtension::ensureTimelinesController(*document);
    CHECK(extension->timelinesController() == &controller);
    CHECK(static_cast<AnimationTimeline&>(timeline).controller() == &controller);
    boxAnimations[0]->setTimeline(&timeline);
    CHECK(!boxAnimations[0]->isSuspended());
    CHECK(!outsideAnimations[0]->isSuspended());
    controller.suspendAnimations();
    CHECK(boxAnimations[0]->isSuspended()); // Traversal proves timeline registration, not just controller lookup.
    CHECK(!outsideAnimations[0]->isSuspended()); // The legacy oracle's timeline is in a different controller.
    controller.resumeAnimations();
    CHECK(!boxAnimations[0]->isSuspended());
    auto& styleController = DocumentAnimationExtension::ensureStyleOriginatedTimelinesController(*document);
    CHECK(extension->styleOriginatedTimelinesController() == &styleController);
    CHECK(DocumentAnimationExtension::resolve(*document) == extension);
    CHECK(layer.timeline(*document) == &timeline);
    CHECK(DocumentAnimationExtension::existingTimeline(*document) == &timeline);
    CHECK(DocumentAnimationExtension::timelinesController(*document) == &controller);
    CHECK(DocumentAnimationExtension::styleOriginatedTimelinesController(*document) == &styleController);
    checkStyleResolution(layer, *document, styleController, namedAnimation);
    // Document::timeline() is still Document's own timeline; the extension's is a separate object until D1 moves it.
    CHECK(&document->timeline() != &timeline);

    resolvedElement = box.get();
    resolvedElementExtension = static_cast<ElementAnimationExtension*>(layer.createElementExtension(*box).release());
    // The resolved extension has no animation data, so the element's own list is empty through the layer even
    // though the element still has the animation in its Element members.
    CHECK(layer.getAnimations(*box, std::nullopt).isEmpty());
    // An absent slot must not fall back to the data still present on this element. N1: the element keeps its animation data in
    // its own extension slot (there is no second, legacy copy), and Element::getAnimations is the layer operation, so a resolver
    // that reports no slot hides the animation from both while the element itself still holds it.
    CHECK(nested->mayHaveKeyframeEffects());
    // Independent oracle (PR #35 review): the element's own slot still holds exactly the relevant animation
    // that the layer and public queries hide, so the empty results below cannot pass vacuously.
    auto* nestedStack = nested->keyframeEffectStack(std::nullopt);
    CHECK(nestedStack);
    auto& nestedEffects = nestedStack->sortedEffects();
    CHECK(nestedEffects.size() == 1);
    CHECK(nestedEffects[0] && nestedEffects[0]->animation() == nestedAnimations[0].ptr());
    CHECK(nestedEffects[0]->animation()->isRelevant());
    CHECK(nested->getAnimations(std::nullopt).isEmpty());
    CHECK(layer.getAnimations(*nested, std::nullopt).isEmpty());
    delete resolvedElementExtension;
    resolvedElementExtension = nullptr;
    resolvedElement = nullptr;

    // Teardown order: the controller detaches, then the timeline is released.
    Ref detachProbe = DetachProbeTimeline::create(*extension);
    controller.addTimeline(detachProbe);
    WeakPtr weakTimeline { timeline };
    layer.detachFromDocument(*document);
    CHECK(detachProbe->didDetachBeforeRelease);
    CHECK(!weakTimeline);
    CHECK(!extension->existingTimeline());
    CHECK(extension->timelinesController() == &controller);
    // Detach the legacy oracle while the resolver fixture is still alive. D1 removes this second storage.
    document->timelinesController()->detachFromDocument();
    resolvedDocument = nullptr;
    resolvedDocumentExtension = nullptr;

    std::fprintf(stdout, "g3-an plumbing OK\n");
    return 0;
}
