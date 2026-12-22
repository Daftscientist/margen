// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// G4 P11 contract checks: the compose pipeline (Style::TreeResolver, Style::Update, RenderTreeUpdater) resolves, interleaves
// layout and applies updates; the lower records and the lower pending-style interface carry its data; every resolution
// assembles an explicit session (facts, session-owned action client, generation) that is refreshed after each interleaved
// layout and read by the lower code; root changes leave through the session's action client; post resolution callbacks
// keep their order. Every check observes a result that a broken switch changes.
#include "config.h"
#include "RenderViewOf.h"
#include "g4_services_decorator.h"
#include "margen/margen.h"
#include "ContainerNodeInlines.h"
#include "DOMImplementation.h"
#include "DocumentUpdateDriver.h"
#include "SVGElement.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "ElementInlines.h"
#include "HTMLElement.h"
#include "HTMLNames.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "LocalFrameViewBase.h"
#include "NodeRenderStyle.h"
#include "Page.h"
#include "PseudoElement.h"
#include "RenderBoxInlines.h"
#include "RenderElement.h"
#include "RenderListItem.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleDOMServices.h"
#include "StylePipeline.h"
#include "StyleResolutionResult.h"
#include "StyleResolutionSessionAssembly.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleTreeResolver.h"
#include "StyleUpdate.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <wtf/text/MakeString.h>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
#define CHECK_EQ(actual, expected) do { auto a_ = (actual); auto e_ = (expected); if (a_ != e_) { std::fprintf(stderr, "FAIL line %d: %s == %s (%lld vs %lld)\n", __LINE__, #actual, #expected, static_cast<long long>(a_), static_cast<long long>(e_)); std::exit(1); } } while (false)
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

static int height(Element& element)
{
    auto* box = dynamicDowncast<RenderBox>(element.renderer());
    CHECK(box);
    return box->borderBoxRect().height().toInt();
}

static void setClass(Element& element, const char* value)
{
    element.setAttribute(HTMLNames::classAttr, AtomString(WTF::String::fromUTF8(value)));
}

// The session-owned action client every resolution creates (ResolutionSession::setClientFactory). It forwards to the live
// client and counts the root style publications, the one operation that the compose pipeline must route through the
// resolution session's client.
static unsigned s_publishedRootChanges;
static unsigned s_sessionClients;

class CountingClient final : public Style::StyleInvalidationClient {
public:
    explicit CountingClient(std::unique_ptr<Style::StyleInvalidationClient>&& inner)
        : m_inner(WTF::move(inner))
    {
    }
    void applyInvalidations(std::span<const Style::StyleInvalidation> batch) final { m_inner->applyInvalidations(batch); }
    void requestStylePass(OptionSet<Style::StyleInvalidationReason> reasons) final { m_inner->requestStylePass(reasons); }
    void publishRootStyleChanges(const Style::StyleRootStyleChanges& changes) final
    {
        ++s_publishedRootChanges;
        m_inner->publishRootStyleChanges(changes);
    }
    void updateRenderViewFontCascade() final { m_inner->updateRenderViewFontCascade(); }

private:
    std::unique_ptr<Style::StyleInvalidationClient> m_inner;
};

static std::unique_ptr<Style::StyleInvalidationClient> createCountingClient(Document& document)
{
    ++s_sessionClients;
    return std::make_unique<CountingClient>(std::make_unique<StyleCompose::LiveInvalidationClient>(document));
}

static void checkReconstruction(const std::function<void()>& layout, Document& document)
{
    // display:none / display:contents
    RefPtr dn = element(document, "dn");
    RefPtr dnc = element(document, "dnc");
    CHECK(dn && dnc);
    CHECK(dn->renderer() && dnc->renderer());
    CHECK(width(*dn) == 40 && width(*dnc) == 40);
    setClass(*dn, "none");
    layout();
    CHECK(!dn->renderer() && !dnc->renderer());
    setClass(*dn, "contents");
    layout();
    CHECK(!dn->renderer() && dn->hasDisplayContents());
    CHECK(dnc->renderer() && width(*dnc) == 40);
    setClass(*dn, "");
    layout();
    CHECK(dn->renderer() && !dn->hasDisplayContents() && width(*dn) == 40);

    // generated content
    RefPtr gc = element(document, "gc");
    CHECK(gc);
    Style::PseudoElementIdentifier before { PseudoElementType::Before };
    Style::PseudoElementIdentifier after { PseudoElementType::After };
    CHECK(!gc->pseudoElementIfExists(before));
    setClass(*gc, "on");
    layout();
    RefPtr beforeElement = gc->pseudoElementIfExists(before);
    CHECK(beforeElement && beforeElement->renderer());
    CHECK(gc->pseudoElementIfExists(after) && gc->pseudoElementIfExists(after)->renderer());
    CHECK(width(*beforeElement) == 30);
    setClass(*gc, "");
    layout();
    CHECK(!gc->pseudoElementIfExists(before) && !gc->pseudoElementIfExists(after));

    // marker
    RefPtr item = element(document, "item");
    CHECK(item);
    auto markerRenderer = [&] {
        auto* listItem = dynamicDowncast<RenderListItem>(item->renderer());
        CHECK(listItem);
        return listItem->markerRenderer();
    };
    CHECK(markerRenderer());
    setClass(*item, "plain");
    layout();
    CHECK(!markerRenderer());
    setClass(*item, "");
    layout();
    CHECK(markerRenderer());

    // first-letter and first-line: a larger first letter/line raises the block, and it returns when removed
    RefPtr firstLetter = element(document, "fl");
    RefPtr firstLine = element(document, "fline");
    CHECK(firstLetter && firstLine);
    int letterHeight = height(*firstLetter);
    int lineHeight = height(*firstLine);
    setClass(*firstLetter, "on");
    setClass(*firstLine, "on");
    layout();
    CHECK(height(*firstLetter) > letterHeight);
    CHECK(height(*firstLine) > lineHeight);
    setClass(*firstLetter, "");
    setClass(*firstLine, "");
    layout();
    CHECK(height(*firstLetter) == letterHeight);
    CHECK(height(*firstLine) == lineHeight);

    // backdrop of a top layer element (a renderer without a DOM pseudo element)
    RefPtr popover = dynamicDowncast<HTMLElement>(element(document, "pop").get());
    CHECK(popover);
    auto hasBackdrop = [&] { return popover->renderer() && popover->renderer()->pseudoElementRenderer(PseudoElementType::Backdrop); };
    CHECK(!hasBackdrop());
    CHECK(!popover->showPopoverInternal().hasException());
    layout();
    CHECK(popover->renderer());
    CHECK(hasBackdrop());
    CHECK(!popover->hidePopoverInternal(FocusPreviousElement::No, FireEvents::No).hasException());
    layout();
    CHECK(!hasBackdrop());

    // SVG renderer updates: an attribute change and a style change
    RefPtr rect = element(document, "sr");
    CHECK(rect && rect->renderer());
    auto rectWidth = [&] { return rect->renderer()->absoluteBoundingBoxRect().width(); };
    CHECK(rectWidth() == 40);
    rect->setAttributeWithoutSynchronization(HTMLNames::widthAttr, AtomString("70"_s));
    layout();
    CHECK(rectWidth() == 70);
    setClass(*rect, "off");
    layout();
    CHECK(!rect->renderer());
    setClass(*rect, "");
    layout();
    CHECK(rect->renderer() && rectWidth() == 70);
    std::puts("G4 P11 reconstruction: GREEN (display none/contents, generated content, marker, first-letter/line, backdrop, SVG)");
}

static void checkRootActions(const std::function<void()>& layout, Document& document)
{
    // The initial containing block update leaves through the action client of the resolution session that produced it (P3
    // handoff, P11b): a root writing mode change reaches the view only through that session's publishRootStyleChanges, in
    // the pass that applies the update.
    auto previousFactory = StyleCompose::ResolutionSession::setClientFactory(createCountingClient);
    CHECK(!previousFactory);
    RefPtr root = document.documentElement();
    CHECK(root);
    CHECK(renderViewOf(document)->writingMode().isHorizontal());

    auto before = s_publishedRootChanges;
    auto clientsBefore = s_sessionClients;
    root->setAttribute(HTMLNames::styleAttr, AtomString("writing-mode:vertical-rl"_s));
    layout();
    CHECK(!renderViewOf(document)->writingMode().isHorizontal());
    CHECK(s_publishedRootChanges == before + 1);
    // Each resolution created its own client; none was fetched from a registry.
    CHECK(s_sessionClients > clientsBefore);

    before = s_publishedRootChanges;
    root->removeAttribute(HTMLNames::styleAttr);
    layout();
    CHECK(renderViewOf(document)->writingMode().isHorizontal());
    CHECK(s_publishedRootChanges == before + 1);

    // An unrelated style change publishes nothing.
    before = s_publishedRootChanges;
    RefPtr unrelated = element(document, "unrelated");
    unrelated->setAttribute(HTMLNames::styleAttr, AtomString("width:21px"_s));
    layout();
    CHECK(width(*unrelated) == 21);
    CHECK(s_publishedRootChanges == before);

    // A lower result applied through a pending update outside any resolution: element records and the root change take the
    // same routes, and the root change leaves through the document's own services (there is no session to own a client).
    G4Test::ScopedDecorator documentServices(document);
    auto result = Style::StyleResolutionResult { };
    auto style = Style::ComputedStyle::clonePtr(*unrelated->renderStyle());
    style->setVisibility(Visibility::Hidden);
    Style::ResolutionRecords::ElementUpdateRecord record { *unrelated, unrelated->parentElementInComposedTree(), { WTF::move(style), { Style::Change::NonInherited }, false, false } };
    result.elements.append(WTF::move(record));
    auto originalRootStyle = Style::ComputedStyle::clonePtr(renderViewOf(document)->style());
    auto rootStyle = Style::ComputedStyle::clonePtr(*originalRootStyle);
    rootStyle->setVisibility(Visibility::Hidden);
    result.root.initialContainingBlockUpdate = WTF::move(rootStyle);
    auto update = makeUnique<Style::Update>(document);
    update->addResolutionResult(WTF::move(result));
    CHECK(update->size() == 1);
    CHECK(update->elementStyle(*unrelated)->visibility() == Visibility::Hidden);
    CHECK(update->pendingElementStyle(*unrelated) == update->elementStyle(*unrelated));
    CHECK(unrelated->renderer()->style().visibility() == Visibility::Visible);
    before = s_publishedRootChanges;
    auto documentBefore = documentServices.get().publishRootCalls;
    document.updateRenderTree(WTF::move(update));
    CHECK(unrelated->renderer()->style().visibility() == Visibility::Hidden);
    CHECK(renderViewOf(document)->style().visibility() == Visibility::Hidden);
    CHECK_EQ(documentServices.get().publishRootCalls, documentBefore + 1);
    CHECK(s_publishedRootChanges == before);
    // Restore the view and the element: the applied record is not what style resolution would produce.
    renderViewOf(document)->setStyle(Style::ComputedStyle::clone(*originalRootStyle));
    unrelated->setAttribute(HTMLNames::styleAttr, AtomString("width:22px"_s));
    layout();
    CHECK(unrelated->renderer()->style().visibility() == Visibility::Visible);
    CHECK(width(*unrelated) == 22);

    StyleCompose::ResolutionSession::setClientFactory(previousFactory);
    std::puts("G4 P11 root actions: GREEN (writing mode via the session's client, unrelated change silent, lower result applied)");
}

static void checkFinalRootAction(const std::function<void()>& layout, Document& document)
{
    // A document with no container or anchor boxes resolves in one pass: its initial containing block update is part of the
    // only (final) application, which must go through the session's client as well, not the document's services.
    auto previousFactory = StyleCompose::ResolutionSession::setClientFactory(createCountingClient);
    CHECK(!previousFactory);
    RefPtr root = document.documentElement();
    CHECK(root);
    CHECK(renderViewOf(document)->writingMode().isHorizontal());
    auto start = StyleCompose::StylePipeline::statistics();
    auto before = s_publishedRootChanges;
    root->setAttribute(HTMLNames::styleAttr, AtomString("writing-mode:vertical-rl"_s));
    layout();
    auto after = StyleCompose::StylePipeline::statistics();
    CHECK_EQ(after.interleavedUpdatesApplied, start.interleavedUpdatesApplied);
    CHECK_EQ(after.finalUpdatesApplied, start.finalUpdatesApplied + 1);
    CHECK(!renderViewOf(document)->writingMode().isHorizontal());
    CHECK(s_publishedRootChanges == before + 1);
    root->removeAttribute(HTMLNames::styleAttr);
    layout();
    CHECK(renderViewOf(document)->writingMode().isHorizontal());
    CHECK(s_publishedRootChanges == before + 2);
    StyleCompose::ResolutionSession::setClientFactory(previousFactory);
    std::puts("G4 P11 final root action: GREEN (single-pass resolution publishes its root change through the session's client)");
}

static void checkPlainPass(const std::function<void()>& layout, Document& document)
{
    using StyleCompose::StylePipeline;
    // A change that needs no geometry resolves and applies in one step: no interleaved layout.
    RefPtr target = element(document, "target");
    CHECK(target && width(*target) == 7);
    auto start = StylePipeline::statistics();
    auto sessionsStart = StyleCompose::ResolutionSession::statistics();
    target->setAttribute(HTMLNames::styleAttr, AtomString("width:23px"_s));
    layout();
    auto plain = StylePipeline::statistics();
    // The resolution assembled its session and, with no interleaved layout, never refreshed it.
    auto sessionsPlain = StyleCompose::ResolutionSession::statistics();
    CHECK_EQ(sessionsPlain.sessionsAssembled, sessionsStart.sessionsAssembled + 1);
    CHECK_EQ(sessionsPlain.refreshes, sessionsStart.refreshes);
    CHECK_EQ(plain.treesResolved, start.treesResolved + 1);
    CHECK_EQ(plain.finalUpdatesApplied, start.finalUpdatesApplied + 1);
    CHECK_EQ(plain.interleavedUpdatesApplied, start.interleavedUpdatesApplied);
    CHECK(width(*target) == 23);
    CHECK_EQ(document.lastStyleUpdateSizeForTesting(), 1u);
    std::puts("G4 P11 plain pass: GREEN (one tree, one final update, no interleaved layout)");
}

static void checkInterleaving(const std::function<void()>& layout, Document& document)
{
    using StyleCompose::StylePipeline;
    RefPtr host = element(document, "cqhost");
    RefPtr child = element(document, "cqchild");
    RefPtr styleChild = element(document, "sqchild");
    CHECK(host && child && styleChild);

    // A size container query interleaves layout, then resumes and finishes in the same pass.
    CHECK(width(*child) == 20);
    auto beforeQuery = StylePipeline::statistics();
    setClass(*host, "wide");
    layout();
    auto queried = StylePipeline::statistics();
    CHECK(queried.interleavedUpdatesApplied > beforeQuery.interleavedUpdatesApplied);
    CHECK(width(*child) == 50);
    setClass(*host, "");
    layout();
    CHECK(width(*child) == 20);

    // A style() container query reads the container's pending style, not the renderer's previous one.
    CHECK(width(*styleChild) == 11);
    RefPtr styleHost = element(document, "sqhost");
    CHECK(styleHost);
    styleHost->setAttribute(HTMLNames::styleAttr, AtomString("--k:on"_s));
    layout();
    CHECK(width(*styleChild) == 44);
    styleHost->removeAttribute(HTMLNames::styleAttr);
    layout();
    CHECK(width(*styleChild) == 11);

    std::puts("G4 P11 interleaving: GREEN (size container, style container reading the pending style)");
}

static void checkSessionGenerations(const std::function<void()>& layout, Document& document)
{
    using StyleCompose::StylePipeline;
    using StyleCompose::ResolutionSession;
    RefPtr host = element(document, "cqhost");
    RefPtr child = element(document, "cqchild");
    CHECK(host && child);
    CHECK(width(*child) == 20);

    // A size container query interleaves layout. Decorate the document's services to see which generation each fact
    // request carried: the first pass asks with the session's initial generation, and after the interleaved layout the
    // resumed pass asks with the refreshed one. Requests from outside a resolution carry 0 (no session), so a lower
    // consumer that reads the document's services instead of the session's facts never shows a later generation.
    G4Test::ScopedDecorator scoped(document);
    auto& state = scoped.get();
    auto pipelineBefore = StylePipeline::statistics();
    auto sessionBefore = ResolutionSession::statistics();
    setClass(*host, "wide");
    layout();
    auto pipelineAfter = StylePipeline::statistics();
    auto sessionAfter = ResolutionSession::statistics();
    CHECK(width(*child) == 50);

    // One refresh per interleaved update the pipeline applied, none otherwise.
    auto interleaved = pipelineAfter.interleavedUpdatesApplied - pipelineBefore.interleavedUpdatesApplied;
    CHECK(interleaved >= 1);
    CHECK_EQ(sessionAfter.refreshes - sessionBefore.refreshes, interleaved);
    CHECK(sessionAfter.sessionsAssembled > sessionBefore.sessionsAssembled);

    // The inputs are re-read for each generation: the viewport facts were asked at assembly (generation 0) and again,
    // with the new generation, by the refresh.
    CHECK(state.viewportGenerations.contains(0u));
    unsigned highestViewport = 0;
    for (auto generation : state.viewportGenerations)
        highestViewport = std::max<unsigned>(highestViewport, generation);
    CHECK(highestViewport >= 1);

    // The query container's facts came from the session: the container is only asked about in the resumed pass, and every
    // request it makes (container selection and the query's own evaluation context) carries the refreshed generation. A
    // consumer that falls back to the document's services reports generation 0 and fails here.
    CHECK(state.containerCalls);
    CHECK(!state.containerGenerations.isEmpty());
    for (auto generation : state.containerGenerations)
        CHECK(generation >= 1);

    // Reporting a different container size through the services changes what the query sees: the lower evaluator reads
    // the session's facts, not the box.
    state.editContainer = [&](const Element& target, Style::ContainerQueryFacts& facts) {
        if (&target == host.get() && facts.contentBoxSize) {
            facts.contentBoxSize = LayoutSize { 100, facts.contentBoxSize->height() };
            facts.contentBoxLogicalWidth = LayoutUnit { 100 };
        }
    };
    setClass(*host, "");
    layout();
    CHECK(width(*child) == 20);
    setClass(*host, "wide");
    layout();
    CHECK(width(*child) == 20); // the box is 240px wide, but the services report 100px: the query stays false
    state.editContainer = nullptr;
    setClass(*host, "");
    layout();
    CHECK(width(*child) == 20);
    std::puts("G4 P11 session: GREEN (assembled per resolution, refreshed per layout generation, read by the lower code)");
}

static unsigned highest(const Vector<Style::StyleResolutionGeneration>& generations)
{
    unsigned result = 0;
    for (auto generation : generations)
        result = std::max<unsigned>(result, generation);
    return result;
}

static void checkResumedPassConsumers(const std::function<void()>& layout, Document& document)
{
    // Style that only resolves in the resumed pass of an interleaved resolution (inside the container's query) reads the
    // refreshed session, never the document's services. The services are told the generation of every request and report
    // different facts for a refreshed generation: viewport units, container units, the outermost SVG element's z-index fact
    // and the container query itself all see the refreshed facts, and the length contexts that read the document instead
    // (generation 0) would see the live ones.
    // The z-index fact of an outermost <svg> is asked only with the layer based SVG engine, which must be on before the element exists.
    Page::forEachPage([&](Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() == &document)
            corePage.settings().setLayerBasedSVGEngineEnabled(true);
    });
    CHECK(document.settings().layerBasedSVGEngineEnabled());
    RefPtr host = element(document, "uhost");
    CHECK(host);
    CHECK(!host->setInnerHTML("<div id=uchild></div><svg id=usvg width=20 height=10></svg>"_s).hasException());
    layout();
    RefPtr child = element(document, "uchild");
    RefPtr svg = element(document, "usvg");
    CHECK(child && svg);
    auto childX = [&] { return child->renderer()->absoluteBoundingBoxRect().x(); };

    // Live facts: 1vh of the 300px viewport, 10cqw of the 240px container.
    setClass(*host, "wide");
    layout();
    CHECK(width(*child) == 50);
    CHECK_EQ(height(*child), 3);
    CHECK_EQ(childX(), 24);
    setClass(*host, "");
    layout();
    CHECK(width(*child) == 20);

    G4Test::ScopedDecorator scoped(document);
    auto& state = scoped.get();
    state.editViewportForGeneration = [](Style::StyleViewportInputs& inputs, Style::StyleResolutionGeneration generation) {
        if (generation < 1)
            return;
        // The refreshed generation reports a viewport twice as tall: 1vh is 6px.
        auto doubled = [](std::optional<FloatSize>& size) {
            if (size)
                size = FloatSize { size->width(), size->height() * 2 };
        };
        doubled(inputs.defaultViewportSize);
        doubled(inputs.smallViewportSize);
        doubled(inputs.largeViewportSize);
        doubled(inputs.dynamicViewportSize);
    };
    state.editContainerForGeneration = [&](const Element& target, Style::StyleResolutionGeneration generation, Style::ContainerQueryFacts& facts) {
        if (generation < 1 || &target != host.get() || !facts.contentBoxSize)
            return;
        // The refreshed generation reports a container of 400px: 10cqw is 40px (and the query (width > 200px) still holds).
        facts.contentBoxSize = LayoutSize { 400, facts.contentBoxSize->height() };
        facts.contentBoxLogicalWidth = LayoutUnit { 400 };
    };
    setClass(*host, "wide");
    layout();
    // Every container request of the resumed pass (selection and box facts of the query and of the container unit) carries the
    // refreshed generation.
    CHECK(!state.containerGenerations.isEmpty());
    for (auto generation : state.containerGenerations)
        CHECK(generation >= 1);
    CHECK(width(*child) == 50);
    CHECK_EQ(height(*child), 6);
    CHECK_EQ(childX(), 40);
    // The SVG element's z-index fact was asked of the provider with the refreshed generation, never with the document's.
    unsigned svgRequests = 0;
    for (auto& [target, generation] : state.elementRequests) {
        if (target != svg.get())
            continue;
        ++svgRequests;
        CHECK(generation >= 1);
    }
    CHECK(svgRequests);
    state.editViewportForGeneration = nullptr;
    state.editContainerForGeneration = nullptr;
    setClass(*host, "");
    layout();
    CHECK(width(*child) == 20);
    std::puts("G4 P11 resumed pass: GREEN (viewport units, container units, SVG z-index fact and query read the refreshed session)");
}

static void checkAnchors(const std::function<void()>& layout, Document& document)
{
    using StyleCompose::StylePipeline;
    // Any style change in a document with anchor positioned boxes interleaves one layout (the first pass of a
    // resolution), then anchor positioning resumes and settles.
    // Anchor positioning resumes after the anchor is laid out, tries the fallback and settles.
    RefPtr anchor = element(document, "anchor");
    RefPtr anchored = element(document, "anchored");
    CHECK(anchor && anchored);
    auto anchorBefore = StylePipeline::statistics();
    int x = anchored->renderer()->absoluteBoundingBoxRect().x();
    anchor->setAttribute(HTMLNames::styleAttr, AtomString("margin-left:80px"_s));
    layout();
    CHECK(StylePipeline::statistics().interleavedUpdatesApplied > anchorBefore.interleavedUpdatesApplied);
    CHECK(anchored->renderer()->absoluteBoundingBoxRect().x() != x);
    anchor->setAttribute(HTMLNames::styleAttr, AtomString("margin-left:380px"_s));
    layout();
    CHECK(anchored->renderer()->absoluteBoundingBoxRect().x() < anchor->renderer()->absoluteBoundingBoxRect().x());
    CHECK(anchored->renderer()->absoluteBoundingBoxRect().maxX() <= 400);
    anchor->removeAttribute(HTMLNames::styleAttr);
    layout();

    // anchor() in a length evaluates in the resumed pass with the refreshed session: the provider is asked for the geometry
    // with a generation >= 1 (a consumer that read the document would ask with 0).
    RefPtr anchoredFn = element(document, "anchoredFn");
    CHECK(anchoredFn);
    G4Test::ScopedDecorator scoped(document);
    auto& state = scoped.get();
    anchor->setAttribute(HTMLNames::styleAttr, AtomString("margin-left:60px"_s));
    layout();
    CHECK(state.anchorCalls);
    CHECK(highest(state.anchorGenerations) >= 1);
    CHECK_EQ(anchoredFn->renderer()->absoluteBoundingBoxRect().x(), anchor->renderer()->absoluteBoundingBoxRect().maxX());
    anchor->removeAttribute(HTMLNames::styleAttr);
    layout();
    std::puts("G4 P11 anchors: GREEN (interleaved resume, position-try fallback, settle, anchor() reads the refreshed session)");
}

static void checkCallbacks(const std::function<void()>&, Document& document)
{
    Vector<int> order;
    CHECK(!Style::postResolutionCallbacksAreSuspended());
    {
        Style::PostResolutionCallbackDisabler outer(document);
        CHECK(Style::postResolutionCallbacksAreSuspended());
        Style::deprecatedQueuePostResolutionCallback([&] { order.append(1); });
        {
            Style::PostResolutionCallbackDisabler inner(document, Style::PostResolutionCallbackDisabler::DrainCallbacks::No);
            Style::deprecatedQueuePostResolutionCallback([&] { order.append(2); });
        }
        CHECK(order.isEmpty());
        CHECK(Style::postResolutionCallbacksAreSuspended());
        Style::deprecatedQueuePostResolutionCallback([&] { order.append(3); });
    }
    CHECK(!Style::postResolutionCallbacksAreSuspended());
    CHECK((order == Vector<int> { 1, 2, 3 }));

    // The computed style path suspends the callbacks through the update driver and releases them balanced.
    RefPtr unrelated = element(document, "unrelated");
    unrelated->setAttribute(HTMLNames::styleAttr, AtomString("width:25px"_s));
    CHECK(unrelated->computedStyle());
    CHECK(!Style::postResolutionCallbacksAreSuspended());
    auto& driver = StyleDOMServices::singleton().updateDriver(document);
    auto token = driver.suspendPostResolutionCallbacks(false);
    CHECK(Style::postResolutionCallbacksAreSuspended());
    bool ran = false;
    Style::deprecatedQueuePostResolutionCallback([&] { ran = true; });
    CHECK(!ran);
    driver.resumePostResolutionCallbacks(token);
    CHECK(!Style::postResolutionCallbacksAreSuspended());
    std::puts("G4 P11 callbacks: GREEN (order, nesting, driver suspension)");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("g4-p11", 400, 300);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style>
      body { margin:0 }
      #dn { width:40px; height:10px }
      #dn.none { display:none } #dn.contents { display:contents }
      #dnc { width:40px; height:10px }
      #gc::before, #gc::after { content:none }
      #gc.on::before { content:'b'; display:block; width:30px; height:5px }
      #gc.on::after { content:'a' }
      #item { display:list-item; list-style:decimal inside }
      #item.plain { list-style:none }
      #fl, #fline { width:200px; font-size:10px; margin:0 }
      #fl.on::first-letter { font-size:40px }
      #fline.on::first-line { font-size:30px }
      #pop { width:50px; height:20px }
      #pop::backdrop { background:rgba(0,0,0,.3) }
      svg { display:block }
      #sr.off { display:none }
      #cqhost { container-type:inline-size; width:100px }
      #cqhost.wide { width:240px }
      #cqchild { width:20px; height:5px }
      @container (width > 200px) { #cqchild { width:50px } }
      #sqhost { container-name:sq }
      #sqchild { width:11px; height:5px }
      @container style(--k: on) { #sqchild { width:44px } }
    </style>
    <div id="dn"><div id="dnc"></div></div>
    <div id="gc"></div>
    <ul><li id="item">item</li></ul>
    <p id="fl">first letter paragraph text</p>
    <p id="fline">first line paragraph text</p>
    <div id="pop" popover></div>
    <svg width="120" height="40"><rect id="sr" width="40" height="20"/></svg>
    <div id="cqhost"><div id="cqchild"></div></div>
    <div id="sqhost"><div id="sqchild"></div></div>
    <div id="unrelated" style="width:7px;height:5px"></div>)HTML", "http://app.test/g4-p11"));
    page->layout();
    RefPtr document = documentForURL("http://app.test/g4-p11");
    CHECK(document);
    auto layout = [&] { page->layout(); };
    auto plainPage = engine->createPage("g4-p11-plain", 400, 300);
    CHECK(plainPage);
    CHECK(plainPage->loadHTML("<!doctype html><style>body{margin:0}</style><div id='target' style='width:7px;height:5px'></div>", "http://app.test/g4-p11-plain"));
    plainPage->layout();
    RefPtr plainDocument = documentForURL("http://app.test/g4-p11-plain");
    CHECK(plainDocument);
    auto plainLayout = [&] { plainPage->layout(); };
    auto anchorPage = engine->createPage("g4-p11-anchor", 400, 300);
    CHECK(anchorPage);
    CHECK(anchorPage->loadHTML(R"HTML(<!doctype html><style>
      body { margin:0 }
      #anchor { anchor-name:--a; width:20px; height:20px; margin-left:40px }
      #anchored { position:absolute; position-anchor:--a; position-area:right; width:15px; height:15px; position-try-fallbacks:flip-inline }
      #anchoredFn { position:absolute; position-anchor:--a; left:anchor(right); top:0; width:9px; height:9px }
    </style>
    <div id="anchor"></div><div id="anchored"></div><div id="anchoredFn"></div>)HTML", "http://app.test/g4-p11-anchor"));
    anchorPage->layout();
    RefPtr anchorDocument = documentForURL("http://app.test/g4-p11-anchor");
    CHECK(anchorDocument);
    auto anchorLayout = [&] { anchorPage->layout(); };
    auto unitsPage = engine->createPage("g4-p11-units", 400, 300);
    CHECK(unitsPage);
    CHECK(unitsPage->loadHTML(R"HTML(<!doctype html><style>
      body { margin:0 }
      svg { display:block }
      #uhost { container-type:inline-size; width:100px }
      #uhost.wide { width:240px }
      #uchild { width:20px; height:5px }
      @container (width > 200px) { #uchild { width:50px; height:1vh; margin-left:10cqw } #usvg { z-index:3 } }
    </style>
    <div id="uhost"></div>)HTML", "http://app.test/g4-p11-units"));
    unitsPage->layout();
    RefPtr unitsDocument = documentForURL("http://app.test/g4-p11-units");
    CHECK(unitsDocument);
    auto unitsLayout = [&] { unitsPage->layout(); };
    checkReconstruction(layout, *document);
    checkPlainPass(plainLayout, *plainDocument);
    checkFinalRootAction(plainLayout, *plainDocument);
    checkInterleaving(layout, *document);
    checkSessionGenerations(layout, *document);
    checkResumedPassConsumers(unitsLayout, *unitsDocument);
    checkAnchors(anchorLayout, *anchorDocument);
    checkRootActions(layout, *document);
    checkCallbacks(layout, *document);
    std::puts("G4 P11 plumbing: GREEN");
    return 0;
}
