// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Invalidation policy probes plus live class/child/stylesheet/CQ/anchor/viewport parity.
#include "config.h"
#include "RenderViewOf.h"
#include "margen/margen.h"
#include "Document.h"
#include "DOMImplementation.h"
#include "HTMLBodyElement.h"
#include "HTMLDocument.h"
#include "StyleScope.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "ContainerNodeInlines.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "ExceptionOr.h"
#include "HTMLNames.h"
#include "LocalFrame.h"
#include "LocalFrameViewBase.h"
#include "LocalFrameInlines.h"
#include "NodeRenderStyle.h"
#include "Page.h"
#include "PseudoElement.h"
#include "RenderBoxInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDOMServices.h"
#include "StyleDocumentScope.h"
#include "StyleEnvironment.h"
#include "StyleResolutionResult.h"
#include "StyleScopeInvalidationServices.h"
#include <cstdio>
#include <cstdlib>
#include <wtf/text/MakeString.h>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
using namespace WebCore;

static Document* documentForURL(const char* url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            result = frame->document();
    });
    return result;
}

class DependencyProbe final : public Style::StyleScopeInvalidationServices {
public:
    bool hasRenderView() const final { return viewExists; }
    Style::StyleMediaQueryViewportState mediaQueryViewportState() const final { return { }; }
    void updateAnchorScrollAdjustments() final { }
    Vector<Style::StyleContainerDependencySnapshot> containerDependencies(Style::StyleResolutionGeneration) const final { return containers; }
    Vector<Style::StyleAnchorDependencySnapshot> anchorDependencies(Style::StyleResolutionGeneration) const final { return anchors; }
    Vector<Style::StyleElementIdentity> positionTryDependencies(Style::StyleResolutionGeneration) const final { return positionTries; }
    void applyInvalidations(std::span<const Style::StyleInvalidation> batch) final
    {
        for (auto& action : batch)
            actions.append(action);
    }
    void requestStylePass(OptionSet<Style::StyleInvalidationReason>) final { }
    void publishRootStyleChanges(const Style::StyleRootStyleChanges&) final { }
    void updateRenderViewFontCascade() final { }
    // The pass brackets its consumption of the facts: every generation it begins it ends.
    Style::StyleResolutionGeneration beginGeneration() final { return ++begun; }
    void endGeneration() final { ++ended; }
    // The dependency pass reads no other fact: the probe answers with no box tree.
    Style::StyleElementRenderFacts elementFacts(const Styleable&, Style::StyleResolutionGeneration) const final { return { }; }
    Style::ContainerQueryFacts containerFacts(const Element&, Style::StyleResolutionGeneration) const final { return { }; }
    std::unique_ptr<Style::ComputedStyle> copyExistingStyle(const Styleable&, Style::StyleResolutionGeneration) const final { return nullptr; }
    Style::StyleViewportInputs viewportInputs(Style::StyleResolutionGeneration) const final { return { }; }
    bool canRender3DTransforms() const final { return false; }
    std::unique_ptr<Style::AnchorEvaluationContext> makeAnchorEvaluationContext(Style::StyleResolutionGeneration generation) const final { return Style::DetachedStyleRenderFactsProvider().makeAnchorEvaluationContext(generation); }
    unsigned begun { 0 };
    unsigned ended { 0 };
    bool viewExists { true };
    Vector<Style::StyleContainerDependencySnapshot> containers;
    Vector<Style::StyleAnchorDependencySnapshot> anchors;
    Vector<Style::StyleElementIdentity> positionTries;
    Vector<Style::StyleInvalidation> actions;
};

static RefPtr<Element> element(Document& document, const char* id)
{
    return document.getElementById(AtomString(WTF::String::fromUTF8(id)));
}

static int width(Element& element)
{
    auto* box = dynamicDowncast<RenderBox>(element.renderer());
    CHECK(box);
    return box->borderBoxRect().width().toInt();
}

static void checkDependencyPolicy(Document& document, Element& container, Element& anchored)
{
    // A standalone lower scope consumes explicit facts. No hidden renderer lookup
    // occurs in its dependency comparison, including anonymous anchors and zero boxes.
    Style::DocumentScope scope(document);
    DependencyProbe probe;
    auto type = container.renderStyle()->containerType();
    probe.containers.append({ { &container, { } }, { 100, 50 }, type });
    Style::DocumentScope::LayoutDependencyUpdateContext first;
    CHECK(scope.invalidateForLayoutDependencies(first, probe));
    CHECK(first.invalidatedContainers.contains(container));
    // The pass reads the dependency lists inside one generation of the services it was given.
    CHECK(probe.begun == 1 && probe.ended == 1);
    Style::DocumentScope::LayoutDependencyUpdateContext heightOnly;
    probe.containers[0].logicalBorderBoxSize.setHeight(90);
    CHECK(!scope.invalidateForLayoutDependencies(heightOnly, probe));
    probe.containers[0].logicalBorderBoxSize.setWidth(101);
    CHECK(scope.invalidateForLayoutDependencies(heightOnly, probe));
    probe.containers[0].logicalBorderBoxSize.setWidth(102);
    CHECK(!scope.invalidateForLayoutDependencies(heightOnly, probe));

    Style::StyleAnchorDependencySnapshot anchor;
    anchor.identifier = 1;
    anchor.absoluteBounds = { 0, 0, 0, 0 }; // a present, anonymous zero-sized anchor
    anchor.containingBlockSizes.append({ 200, 200 });
    anchor.dependents.append({ &anchored, { } });
    anchor.dependents.append({ &anchored, { } }); // deduplicate actual targets
    probe.anchors.append(anchor);
    probe.positionTries.append({ &anchored, { } }); // shared once-per-pass set
    Style::DocumentScope::LayoutDependencyUpdateContext anchorFirst;
    CHECK(scope.invalidateForLayoutDependencies(anchorFirst, probe));
    CHECK(anchorFirst.invalidatedAnchorPositioned.contains(anchored));
    CHECK(probe.actions.size() == 1);
    CHECK(probe.actions[0].identity.element == &anchored);
    CHECK(probe.actions[0].reasons.contains(Style::StyleInvalidationReason::Layout));
    probe.positionTries.clear();
    Style::DocumentScope::LayoutDependencyUpdateContext same;
    CHECK(!scope.invalidateForAnchorDependencies(same, probe));
    probe.anchors[0].containingBlockSizes[0].setHeight(201);
    CHECK(scope.invalidateForAnchorDependencies(same, probe));
    CHECK(probe.actions.size() == 2);
    probe.anchors[0].identifier = 2; // reconstructed box with identical geometry
    Style::DocumentScope::LayoutDependencyUpdateContext reconstructed;
    CHECK(scope.invalidateForAnchorDependencies(reconstructed, probe));
    CHECK(probe.actions.size() == 3);
    // A dependent pseudo is deduplicated as the actual pseudo, never its host.
    Style::PseudoElementIdentifier before { PseudoElementType::Before };
    RefPtr pseudo = anchored.pseudoElementIfExists(before);
    CHECK(pseudo);
    probe.anchors[0].identifier = 3;
    probe.anchors[0].dependents = { { &anchored, before } };
    Style::DocumentScope::LayoutDependencyUpdateContext pseudoContext;
    CHECK(scope.invalidateForAnchorDependencies(pseudoContext, probe));
    CHECK(pseudoContext.invalidatedAnchorPositioned.contains(*pseudo));
    CHECK(!pseudoContext.invalidatedAnchorPositioned.contains(anchored));
    CHECK(probe.actions.size() == 4);
    CHECK(probe.actions.last().identity.element == pseudo.get());
    probe.viewExists = false;
    Style::DocumentScope::LayoutDependencyUpdateContext absent;
    CHECK(!scope.invalidateForLayoutDependencies(absent, probe));
    probe.viewExists = true;
    Style::DocumentScope::LayoutDependencyUpdateContext restored;
    CHECK(!scope.invalidateForLayoutDependencies(restored, probe));
    std::puts("G4 P3 dependency policy: GREEN (axes, order, deduplication, anonymous/zero anchors, containing blocks, reconstruction, absent view)");
}

static void checkDetachedServices(Document& source)
{
    Ref document = source.implementation().createHTMLDocument("detached"_s);
    CHECK(!renderViewOf(document.get()));
    // A document without render state has no live services bound: its scope answers with the lower detached ones.
    auto& services = Style::documentStyleServices(document);
    CHECK(!services.hasRenderView());
    CHECK(services.mediaQueryViewportState() == Style::StyleMediaQueryViewportState());
    CHECK(services.containerDependencies(0).isEmpty());
    CHECK(services.anchorDependencies(0).isEmpty());
    CHECK(services.positionTryDependencies(0).isEmpty());
    RefPtr body = document->body();
    CHECK(body);
    // No render tree means no active author sheets, so use inline declarations.
    CHECK(!body->setInnerHTML("<section id=parent><div id=first style='display:block;visibility:hidden;width:10vw'></div><div id=last style='display:block;direction:rtl;visibility:hidden'></div></section>"_s).hasException());
    RefPtr parent = element(document, "parent");
    RefPtr first = element(document, "first");
    RefPtr last = element(document, "last");
    CHECK(parent && first && last);
    CHECK(first->computedStyle()->visibility() == Visibility::Hidden);
    CHECK(last->computedStyle()->writingMode().isBidiRTL());
    Style::documentScope(document.get()).updateAnchorPositioningStateAfterStyleResolution();
    CHECK(!parent->removeChild(*first).hasException());
    CHECK(last->computedStyle()->visibility() == Visibility::Hidden);
    Style::documentScope(document.get()).didChangeViewportSize();
    CHECK(last->computedStyle()->writingMode().isBidiRTL());
    CHECK(!last->renderStyle());
    services.updateAnchorScrollAdjustments();
    services.requestStylePass({ Style::StyleInvalidationReason::Root });
    Style::StyleRootStyleChanges changes;
    changes.initialContainingBlockUpdate = Style::ComputedStyle::createPtr();
    services.publishRootStyleChanges(changes);
    CHECK(!renderViewOf(document.get()));
    std::puts("G4 P3 detached default: GREEN (resolve, first/last child, viewport, absent root actions)");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("g4-p3", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style id="sheet">
      body { margin:0 }
      #container { container-type:inline-size; width:100px }
      #container.wide { width:240px }
      #container::before { content:''; display:block; container-type:size; width:7px; height:7px }
      #query { width:20px; height:10px }
      @container (width > 200px) { #query { width:50px } }
      #children > div { width:10px; height:10px }
      #children > div:first-child { width:30px }
      #children > div:last-child { height:40px }
      .t { width:10px; height:5px } .pfx-* { width:33px } .kid { width:4px; height:5px } .anc-* > .kid { width:9px }
      #anchor { anchor-name:--a; width:20px; height:20px; margin-left:40px }
      #anchored { position:absolute; position-anchor:--a; position-area:right; width:15px; height:15px; position-try-fallbacks:flip-inline }
      #anchored::before { content:''; position:absolute; position-anchor:--a; position-area:right; width:3px; height:3px }
      @keyframes viewport { from { width:10vw } to { width:20vw } }
      #animated { height:10px; animation:viewport 10s linear infinite paused }
    </style>
    <div id="container"><div id="query"></div></div>
    <div id="children"><div id="old"></div></div>
    <div id="anchor"></div><div id="anchored"></div><div id="animated"></div>
    <div id="prefix" class="t"></div><div id="anc"><div id="kid" class="kid"></div></div>
    <div id="unrelated" style="width:7px"></div>)HTML", "http://app.test/g4-p3"));
    page->layout();
    RefPtr document = documentForURL("http://app.test/g4-p3");
    CHECK(document);
    checkDetachedServices(*document);
    RefPtr container = element(*document, "container");
    RefPtr query = element(*document, "query");
    RefPtr children = element(*document, "children");
    RefPtr old = element(*document, "old");
    RefPtr anchor = element(*document, "anchor");
    RefPtr anchored = element(*document, "anchored");
    RefPtr animated = element(*document, "animated");
    CHECK(container && query && children && old && anchor && anchored && animated);
    CHECK(width(*query) == 20);
    container->setAttribute(HTMLNames::classAttr, AtomString("wide"_s));
    page->layout();
    CHECK(width(*query) == 50);
    CHECK(width(*old) == 30);
    CHECK(!children->setInnerHTML("<div id='new'></div><div id='old'></div>"_s).hasException());
    page->layout();
    old = element(*document, "old");
    CHECK(width(*element(*document, "new")) == 30);
    CHECK(width(*old) == 10);
    CHECK(!children->removeChild(*element(*document, "new")).hasException());
    page->layout();
    CHECK(width(*old) == 30);
    {
        RefPtr prefix = element(*document, "prefix");
        RefPtr anc = element(*document, "anc");
        RefPtr kid = element(*document, "kid");
        CHECK(width(*prefix) == 10 && width(*kid) == 4);
        prefix->setAttribute(HTMLNames::classAttr, AtomString("t pfx-a"_s));
        page->layout();
        CHECK(width(*prefix) == 33);
        prefix->setAttribute(HTMLNames::classAttr, AtomString("t x-pfx-a pfx"_s));
        page->layout();
        CHECK(width(*prefix) == 10);
        // Nothing is left after the prefix, so it does not match: https://drafts.csswg.org/selectors-5/#class-prefix
        prefix->setAttribute(HTMLNames::classAttr, AtomString("t pfx-"_s));
        page->layout();
        CHECK(width(*prefix) == 10);
        prefix->setAttribute(HTMLNames::classAttr, AtomString("t"_s));
        page->layout();
        CHECK(width(*prefix) == 10);
        anc->setAttribute(HTMLNames::classAttr, AtomString("anc-1"_s));
        page->layout();
        CHECK(width(*kid) == 9);
        anc->setAttribute(HTMLNames::classAttr, AtomString("other"_s));
        page->layout();
        CHECK(width(*kid) == 4);
        std::puts("CLASSPREFIX-PROBE OK");
    }
    RefPtr sheet = element(*document, "sheet");
    CHECK(!sheet->setInnerHTML(makeString(sheet->textContent(), "#unrelated { width:19px !important }"_s)).hasException());
    page->layout();
    CHECK(width(*element(*document, "unrelated")) == 19);
    auto before = anchored->renderer()->absoluteBoundingBoxRect().x();
    anchor->setAttribute(HTMLNames::styleAttr, AtomString("margin-left:80px"_s));
    page->layout();
    CHECK(anchored->renderer()->absoluteBoundingBoxRect().x() != before);
    CHECK(width(*animated) == 40);
    page->setViewport(600, 300, 1);
    page->layout();
    CHECK(width(*animated) == 60);

    // The document's render state bound the live services to its style scope.
    auto& services = Style::documentStyleServices(*document);
    CHECK(services.hasRenderView());
    // P11 owns production callers. These must match setStyle(clone) and scheduling.
    auto originalRootStyle = Style::ComputedStyle::clonePtr(renderViewOf(*document)->style());
    Style::StyleRootStyleChanges rootChanges;
    rootChanges.initialContainingBlockUpdate = Style::ComputedStyle::clonePtr(*originalRootStyle);
    rootChanges.initialContainingBlockUpdate->setVisibility(Visibility::Hidden);
    services.publishRootStyleChanges(rootChanges);
    CHECK(renderViewOf(*document)->style().visibility() == Visibility::Hidden);
    CHECK(rootChanges.initialContainingBlockUpdate->visibility() == Visibility::Hidden);
    rootChanges.initialContainingBlockUpdate = WTF::move(originalRootStyle);
    services.publishRootStyleChanges(rootChanges);
    page->layout();
    CHECK(!document->hasPendingStyleRecalc());
    // Same as the old direct Document::scheduleStyleRecalc call: a clean tree only arms the timer.
    services.requestStylePass({ Style::StyleInvalidationReason::Root });
    CHECK(!document->hasPendingStyleRecalc());
    page->layout();
    RefPtr scheduled = element(*document, "unrelated");
    CHECK(scheduled);
    scheduled->setAttribute(HTMLNames::styleAttr, AtomString("width:23px !important"_s));
    CHECK(document->hasPendingStyleRecalc());
    services.requestStylePass({ Style::StyleInvalidationReason::Root });
    CHECK(document->hasPendingStyleRecalc());
    page->layout();
    CHECK(!document->hasPendingStyleRecalc());
    CHECK(width(*scheduled) == 23);
    std::puts("G4 P3 P11 root actions: GREEN (publish clone, request style pass)");
    // The dependency lists hand out identities for one generation.
    auto generation = services.beginGeneration();
    auto snapshots = services.containerDependencies(generation);
    CHECK(!snapshots.isEmpty());
    bool sawInlineSize = false;
    bool sawPseudoSize = false;
    for (auto& snapshot : snapshots) {
        if (snapshot.container.element != container.get())
            continue;
        CHECK(!snapshot.container.pseudoElementIdentifier);
        sawInlineSize |= snapshot.containerType.hasInlineSize();
        sawPseudoSize |= snapshot.containerType.hasSize();
    }
    CHECK(sawInlineSize && sawPseudoSize);
    auto anchors = services.anchorDependencies(generation);
    CHECK(!anchors.isEmpty());
    CHECK(anchors[0].identifier);
    CHECK(anchors[0].identifier == services.anchorDependencies(generation)[0].identifier);
    services.endGeneration();
    CHECK(services.mediaQueryViewportState() == Style::StyleMediaQueryViewportState(document->frameView()->layoutSize(), document->styleEnvironment()->pageZoomFactor(), document->printing()));
    // Force a real position-try fallback, then restore the wider viewport.
    anchor->setAttribute(HTMLNames::styleAttr, AtomString("margin-left:380px"_s));
    page->setViewport(400, 300, 1);
    page->layout();
    CHECK(anchored->renderer()->absoluteBoundingBoxRect().x() < anchor->renderer()->absoluteBoundingBoxRect().x());
    CHECK(anchored->renderer()->absoluteBoundingBoxRect().maxX() <= 400);
    checkDependencyPolicy(*document, *container, *anchored);
    std::puts("G4 P3 integrated invalidation: GREEN (class, child, stylesheet, container query, anchor/position-try, viewport animation)");
}
