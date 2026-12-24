// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "margen/margen.h"
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include "../WebCore/style/PseudoElementRequest.h"
#include <WebCore/HTMLNames.h>
#include "../WebCore/rendering/updating/RenderTreeBuilder.h"
#include <WebCore/FrameViewStageClients.h>
#include <WebCore/LayoutAttachment.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameViewBase.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/Page.h>
#include <WebCore/HitTestLocation.h>
#include <WebCore/NullGraphicsContext.h>
#include <WebCore/PaintInfo.h>
#include <WebCore/PaintPhase.h>
#include <WebCore/RenderBoxStageClients.h>
#include <WebCore/RenderElementStageClients.h>
#include <WebCore/RenderLayoutClient.h>
#include "../WebCore/rendering/stage/a1/RenderObjectStageClients.h"
#include "LayoutBox.h"
#include "LayoutBoxGeometry.h"
#include "LayoutInitialContainingBlock.h"
#include "LayoutState.h"
#include "LayoutElementBox.h"
#include "LayoutInlineTextBox.h"
#include "LayoutIntegrationCoverage.h"
#include <WebCore/Settings.h>
#include <WebCore/RenderPaintClient.h>
#include <WebCore/RenderStageServices.h>
#include <WebCore/RenderBox.h>
#include "RenderBlockFlowInlines.h"
#include "RenderCombineText.h"
#include <WebCore/InlineRendererStageClients.h>
#include "RenderObjectInlines.h"
#include "../WebCore/layout/algorithms/g5/i1/RenderTextLayoutInlines.h"
#include <WebCore/FrameDestructionObserverInlines.h>
#include <WebCore/RenderObjectNode.h>
#include <WebCore/RenderTreeAsText.h>
#include <WebCore/RenderView.h>
#include <wtf/RefCounted.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)
using namespace WebCore;
class ProbeFamily : public RenderStageClient {
public:
    virtual unsigned visit(RenderObject&) = 0;
};
class Probe final : public ProbeFamily, public RefCounted<Probe> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    unsigned visit(RenderObject&) final { return ++m_count; }
private:
    unsigned m_count { 0 };
};
class ProbeAttachment final : public LayoutAttachment, public RefCounted<ProbeAttachment> {
public:
    explicit ProbeAttachment(std::vector<unsigned>& events, bool rendererDetached = true) : m_events(events), m_rendererDetached(rendererDetached) { }
    ~ProbeAttachment() { m_events.push_back(2); }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetach(RenderObject& renderer) final { CHECK(!renderStageServices(renderer) == m_rendererDetached); m_events.push_back(1); }
    uint64_t publishedGeometryVersion() const final { return 7; }
    bool needsLayout() const final { return false; }
private:
    std::vector<unsigned>& m_events;
    bool m_rendererDetached;
};
class ProbeLayout final : public RenderLayoutClient, public RefCounted<ProbeLayout> {
public:
    explicit ProbeLayout(unsigned& runs) : m_runs(runs) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void layout(RenderElement&) final { ++m_runs; }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox&) const final { return { }; }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject&) final { }
private:
    unsigned& m_runs;
};
class ProbePaint final : public RenderPaintClient, public RefCounted<ProbePaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void paint(RenderElement&, PaintInfo&, const LayoutPoint&) final { }
    void willDetachRenderer(RenderObject&) final { }
};
// A typed family with a lifecycle hook but no base client of its kind.
class LifecycleFamily final : public RenderStageClient, public RenderStageFamilyLifecycle, public RefCounted<LifecycleFamily> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++detaches; }
    unsigned detaches { 0 };
};
static void installProbe(RenderStageServices& services, Document&)
{
    CHECK(services.installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Ok);
}
static RefPtr<Document> documentWithURL(const char* url)
{
    RefPtr<Document> found;
    Page::forEachPage([&](Page& p) {
        auto* frame = p.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url)) found = frame->document();
    });
    return found;
}
// Every renderer that holds a layout box has exactly one registered attachment
// and the box points back at it. Returns the number of boxed renderers.
static unsigned boxedRenderers(Document& document)
{
    auto* services = renderStageServices(document); CHECK(services);
    unsigned boxed = 0;
    for (RenderObject* r = renderViewOf(document); r; r = r->nextInPreOrder()) {
        auto* attachment = services->layoutAttachment(*r);
        CHECK(!!r->layoutBox() == !!attachment);
        if (attachment) { CHECK(r->layoutBox()->rendererForIntegration() == r); ++boxed; }
    }
    return boxed;
}
static unsigned liveAttachments() { auto c = renderObjectLayoutAttachmentCounters(); return c.created - c.destroyed; }
// Quiescent point: every released attachment was notified exactly once (detached
// == destroyed) and none leaked (live attachments == boxed renderers + baseline).
#define CHECK_ATTACHMENTS_BALANCED(document, baseline) do { \
    auto c = renderObjectLayoutAttachmentCounters(); \
    CHECK(c.detached == c.destroyed); \
    CHECK(liveAttachments() == (baseline) + boxedRenderers(document)); \
} while (false)
static RenderObject* firstInlineBlock(Document& document)
{
    for (RenderObject* r = renderViewOf(document); r; r = r->nextInPreOrder()) {
        if (r->isRenderBlockFlow() && !r->isRenderView() && r->childrenInline() && r->layoutBox() && r->firstChildSlow())
            return r;
    }
    return nullptr;
}
// The layout box can die before, during or after its renderer is detached; each
// order must release the attachment exactly once and leave nothing behind.
static void checkLayoutAttachmentTeardown(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-teardown";
    const unsigned baseline = liveAttachments();
    auto before = renderObjectLayoutAttachmentCounters();
    CHECK(before.detached == before.destroyed);
    auto page = engine.createPage("g5-teardown", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0}</style><p id=a>alpha <b id=b>beta</b> gamma <i>delta</i></p><p id=c>epsilon zeta eta</p><div>theta <span>iota</span></div>", url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);
    auto built = renderObjectLayoutAttachmentCounters();
    CHECK(built.created > before.created);
    CHECK_ATTACHMENTS_BALANCED(*document, baseline);
    CHECK(boxedRenderers(*document) > 3);
    auto* services = renderStageServices(*document); CHECK(services);

    // 1. Box destroyed while its renderer is still registered (inline content invalidation).
    {
        auto b = document->getElementById(WTF::String::fromUTF8("b")); CHECK(b);
        auto beforeRemoval = renderObjectLayoutAttachmentCounters();
        CHECK(!b->remove().hasException());
        page->layout();
        auto after = renderObjectLayoutAttachmentCounters();
        CHECK(after.destroyed > beforeRemoval.destroyed);
        CHECK_ATTACHMENTS_BALANCED(*document, baseline);
    }
    // 2. Box outlives the renderer's detach: the block's own box stays in its tree,
    //    only the back-pointer and the attachment go.
    RenderObject* block = firstInlineBlock(*document); CHECK(block);
    {
        auto* box = block->layoutBox(); CHECK(box); CHECK(box->rendererForIntegration() == block);
        auto beforeDetach = renderObjectLayoutAttachmentCounters();
        services->detachRenderer(*block);
        auto afterDetach = renderObjectLayoutAttachmentCounters();
        CHECK(!block->layoutBox()); CHECK(!services->layoutAttachment(*block));
        CHECK(!box->rendererForIntegration());
        CHECK(afterDetach.detached > beforeDetach.detached);
        CHECK(afterDetach.detached == afterDetach.destroyed); // hook delivered once per released attachment
        CHECK(services->attachRenderer(*block) == RenderStageStatus::Ok); // Back under normal teardown.
        CHECK(renderStageServices(*block) == services);
    }
    // 3. Box destroyed during the renderer's own detach (the subtree is torn down
    //    while detachRenderer runs its callbacks).
    {
        auto beforeDestroy = renderObjectLayoutAttachmentCounters();
        auto* view = renderViewOf(*document); CHECK(view);
        RenderObject* siblingRenderer = nullptr;
        for (RenderObject* r = view; r; r = r->nextInPreOrder()) {
            if (r != block && r->isRenderBlockFlow() && !r->isRenderView() && r->childrenInline() && r->layoutBox() && r->firstChildSlow())
                siblingRenderer = r;
        }
        CHECK(siblingRenderer);
        CHECK(siblingRenderer->layoutBox());
        {
            RenderTreeBuilder builder(*view);
            builder.destroy(*siblingRenderer);
        }
        auto afterDestroy = renderObjectLayoutAttachmentCounters();
        CHECK(afterDestroy.destroyed > beforeDestroy.destroyed);
        CHECK(afterDestroy.detached == afterDestroy.destroyed);
    }
    // 4. Whole-document teardown with the remaining inline content: nothing leaks.
    CHECK(page->loadHTML("<p>replacement <b>tree</b></p>", "http://app.test/g5-teardown-next"));
    page->layout();
    auto next = documentWithURL("http://app.test/g5-teardown-next"); CHECK(next);
    CHECK(!documentWithURL(url));
    document = nullptr; services = nullptr; block = nullptr;
    CHECK_ATTACHMENTS_BALANCED(*next, baseline);
    CHECK(page->loadHTML("<!doctype html><p>done</p>", "http://app.test/g5-teardown-done"));
    page->layout();
    next = nullptr;
    page = nullptr;
    auto done = renderObjectLayoutAttachmentCounters();
    CHECK(done.detached == done.destroyed);
    CHECK(liveAttachments() == baseline); // Every attachment of this page is gone.
}

// ---- G5 A2: the RenderElement / RenderLayerModelObject stage families --------------------------------
// Fake clients record which operation reached them and answer with values the real
// implementations never produce, so a lower entry that stops dispatching (or dispatches to a stale
// handle) changes an observable result.
struct FakeElementLog {
    unsigned layoutChildren { 0 }, willChange { 0 }, didChange { 0 }, anchorRects { 0 };
    unsigned repaintAfterLayout { 0 }, fixedRoot { 0 }, accelerated { 0 }, outlineAuto { 0 };
    unsigned pseudo { 0 }, snapshots { 0 };
    unsigned layoutDetaches { 0 }, paintDetaches { 0 }, styleDetaches { 0 };
};
class FakeElementLayout final : public RenderElementLayoutClient, public RefCounted<FakeElementLayout> {
public:
    explicit FakeElementLayout(FakeElementLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject& renderer) final
    {
        ++m_log.layoutDetaches;
        if (auto* element = dynamicDowncast<RenderElement>(renderer))
            element->releaseStageHandles();
    }
    void layoutChildren(RenderElement&) final { ++m_log.layoutChildren; }
    void layoutBoxStyleWillChange(RenderElement&, const Style::ComputedStyle&, Style::Difference) final { ++m_log.willChange; }
    void layoutBoxStyleDidChange(RenderElement&) final { ++m_log.didChange; }
    LayoutRect absoluteAnchorRect(const RenderElement&, bool*) final { ++m_log.anchorRects; return { LayoutUnit(1), LayoutUnit(2), LayoutUnit(3), LayoutUnit(4) }; }
    MarginRect absoluteAnchorRectWithScrollMargin(const RenderElement&, bool*) final { ++m_log.anchorRects; return { { LayoutUnit(5), LayoutUnit(6), LayoutUnit(7), LayoutUnit(8) }, { LayoutUnit(1), LayoutUnit(2), LayoutUnit(3), LayoutUnit(4) } }; }
#if ENABLE(TEXT_AUTOSIZING)
    void adjustComputedFontSizesOnBlocks(RenderElement&, float, float) final { }
    void resetTextAutosizing(RenderElement&) final { }
#endif
private:
    FakeElementLog& m_log;
};
class FakeElementPaint final : public RenderElementPaintClient, public RefCounted<FakeElementPaint> {
public:
    explicit FakeElementPaint(FakeElementLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject& renderer) final
    {
        ++m_log.paintDetaches;
        if (auto* element = dynamicDowncast<RenderElement>(renderer))
            element->releaseStageHandles();
    }
    void paintAsInlineBlock(RenderElement&, PaintInfo&, const LayoutPoint&) final { }
    void paintOutline(RenderElement&, PaintInfo&, const LayoutRect&) final { }
    void issueRepaintForOutlineAuto(RenderElement&, float) final { ++m_log.outlineAuto; }
    bool repaintAfterLayoutIfNeeded(RenderElement&, SingleThreadWeakPtr<const RenderLayerModelObject>&&, RequiresFullRepaint, const RenderObject::RepaintRects&, const RenderObject::RepaintRects&) final { ++m_log.repaintAfterLayout; return true; }
    bool supportsFixedRootBackgroundCompositing(const RenderElement&) final { ++m_log.fixedRoot; return true; }
    bool startAnimation(RenderLayerModelObject&, double, const GraphicsLayerAnimation&, const BlendingKeyframes&) final { return false; }
    void animationPaused(RenderLayerModelObject&, double, const BlendingKeyframes&) final { }
    void animationFinished(RenderLayerModelObject&, const BlendingKeyframes&) final { }
    void transformRelatedPropertyDidChange(RenderLayerModelObject&) final { }
    void suspendAnimations(RenderLayerModelObject&, MonotonicTime) final { }
    bool hasAcceleratedCompositing(const RenderLayerModelObject&) final { ++m_log.accelerated; return true; }
    bool shouldPaintSVGRenderer(const RenderLayerModelObject&, const PaintInfo&, OptionSet<PaintPhase>) final { return false; }
    void paintSVGClippingMask(const RenderLayerModelObject&, PaintInfo&, const FloatRect&) final { }
    void paintSVGMask(const RenderLayerModelObject&, PaintInfo&, const LayoutPoint&) final { }
    void paintSVGEventRegion(RenderLayerModelObject&, PaintInfo&, const LayoutPoint&) final { }
private:
    FakeElementLog& m_log;
};
class FakeElementStyle final : public RenderElementStyleClient, public RefCounted<FakeElementStyle> {
public:
    explicit FakeElementStyle(FakeElementLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject& renderer) final
    {
        ++m_log.styleDetaches;
        if (auto* element = dynamicDowncast<RenderElement>(renderer))
            element->releaseStageHandles();
    }
    std::unique_ptr<Style::ComputedStyle> resolvePseudoElementStyle(Element&, const Style::PseudoElementRequest&, const Style::ComputedStyle& parentStyle) final
    {
        ++m_log.pseudo;
        return Style::ComputedStyle::clonePtr(parentStyle);
    }
    void captureAnchorScrollSnapshots(RenderBox&) final { ++m_log.snapshots; }
private:
    FakeElementLog& m_log;
};
// BL-1: the layout core takes the document facts it needs as data. The settings block and the quirks mode are filled from
// the document by the integration layer, and the inline content caches belong to the LayoutState (not to renderers).
static void checkLayoutCoreInputs(Document& document, RenderView& view)
{
    auto& settings = document.settings();
    auto layoutSettings = LayoutIntegration::boxLayoutSettings(document);
    CHECK(layoutSettings.textShapingAcrossInlineBoxes == settings.textShapingAcrossInlineBoxes());
    CHECK(layoutSettings.useIFCForSVGText == settings.useIFCForSVGText());
    CHECK(layoutSettings.gridFormattingContextIntegrationEnabled == settings.gridFormattingContextIntegrationEnabled());
    CHECK(layoutSettings.anonymousBlockGenerationDisabled == settings.anonymousBlockGenerationDisabled());
    auto quirksMode = LayoutIntegration::layoutQuirksMode(document);
    CHECK((quirksMode == Layout::LayoutState::QuirksMode::Yes) == document.inQuirksMode());
    CHECK((quirksMode == Layout::LayoutState::QuirksMode::Limited) == document.inLimitedQuirksMode());

    // Flip one flag so the check below cannot pass by accident of the defaults.
    layoutSettings.textShapingAcrossInlineBoxes = !layoutSettings.textShapingAcrossInlineBoxes;
    // The root box outlives the state, as the integration layer guarantees for real trees.
    Layout::InitialContainingBlock root { Style::ComputedStyle::clone(view.style()) };
    root.setIsInlineIntegrationRoot();
    {
        Layout::LayoutState state { document.securityOrigin(), quirksMode, layoutSettings, root, Layout::LayoutState::Type::Secondary, { }, { }, { }, { } };
        CHECK(state.isTextShapingAcrossInlineBoxesEnabled() == layoutSettings.textShapingAcrossInlineBoxes);
        CHECK(state.inQuirksMode() == document.inQuirksMode());
        auto& cache = state.inlineContentCache(root);
        CHECK(&state.inlineContentCache(root) == &cache); // Created once, then reused.
        state.destroyInlineContentCache(root);
        state.inlineContentCache(root); // Created again; the state releases it when it is destroyed.
    }
}
static RenderLayerModelObject* elementRenderer(Document& document, const char* id)
{
    auto element = document.getElementById(WTF::String::fromUTF8(id)); CHECK(element);
    auto* renderer = dynamicDowncast<RenderLayerModelObject>(element->renderer()); CHECK(renderer);
    return renderer;
}
static void checkRenderElementStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-a2";
    auto page = engine.createPage("g5-a2", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0} #a{width:50px;height:20px} #o{outline:3px solid blue;width:40px;height:10px} .f{display:flex} .i{display:inline-block;width:10px;height:10px} p::selection{color:#f00}</style>"
        "<div id=a>alpha <b id=b>beta</b></div><div id=o>out</div><div class=f><span class=i>x</span></div><p id=p>sel</p>", url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);

    // 1. Integrated stages: the real families execute the moved bodies and count them.
    {
        auto layoutBefore = renderElementLayoutCounters();
        auto paintBefore = renderElementPaintCounters();
        auto styleBefore = renderElementStyleCounters();
        auto* a = elementRenderer(*document, "a");
        document->getElementById(WTF::String::fromUTF8("a"))->setAttribute(HTMLNames::styleAttr, AtomString("width:90px;color:red"_s));
        page->layout();
        auto layoutAfter = renderElementLayoutCounters();
        auto paintAfter = renderElementPaintCounters();
        CHECK(layoutAfter.boxStyleWillChange > layoutBefore.boxStyleWillChange);
        CHECK(layoutAfter.boxStyleDidChange > layoutBefore.boxStyleDidChange);
        CHECK(paintAfter.repaintAfterLayout > paintBefore.repaintAfterLayout);
        // The anchor rectangle is the border box in absolute coordinates (width came from the new style).
        auto anchor = a->absoluteAnchorRect();
        CHECK(anchor.width() == 90 && anchor.height() == 20);
        CHECK(renderElementLayoutCounters().anchorRects == layoutAfter.anchorRects + 1);
        auto margin = a->absoluteAnchorRectWithScrollMargin();
        CHECK(margin.anchorRect == anchor);
        CHECK(renderElementLayoutCounters().anchorRects == layoutAfter.anchorRects + 2);
        // Painting reaches the outline and inline-block executors.
        Margen::Bitmap bitmap;
        CHECK(page->paint(bitmap));
        auto painted = renderElementPaintCounters();
        CHECK(painted.paintOutline > paintBefore.paintOutline);
        CHECK(painted.paintAsInlineBlock > paintBefore.paintAsInlineBlock);
        // A ::selection rule resolves through the compose-stage style client.
        auto* p = elementRenderer(*document, "p");
        auto resolved = p->resolvePseudoElementStyle({ PseudoElementType::Selection }, &p->style(), &p->style());
        CHECK(resolved);
        CHECK(renderElementStyleCounters().pseudoStyleResolutions == styleBefore.pseudoStyleResolutions + 1);
    }

    // 2. Explicit context with fake families: dispatch, the answers come from the fakes, and
    //    detaching a service revokes the cached handle instead of reusing it.
    {
        auto* p = elementRenderer(*document, "p");
        auto* services = renderStageServices(*document); CHECK(services);
        CHECK(!p->hasAcceleratedCompositing()); // The integrated CPU path has no accelerated compositing.
        services->detachRenderer(*p);
        FakeElementLog log;
        unsigned runs = 0;
        auto fake = RenderStageServices::create();
        CHECK(fake->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Ok);
        CHECK(fake->installPaint(adoptRef(*new ProbePaint)) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderElementLayoutClient>(adoptRef(*new FakeElementLayout(log)), RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderElementPaintClient>(adoptRef(*new FakeElementPaint(log)), RenderStageKind::Paint) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderElementStyleClient>(adoptRef(*new FakeElementStyle(log))) == RenderStageStatus::Ok);
        {
            RenderStageRendererBinding binding(fake, *p);
            p->RenderElement::layout();
            CHECK(log.layoutChildren == 1);
            CHECK(p->absoluteAnchorRect() == LayoutRect(LayoutUnit(1), LayoutUnit(2), LayoutUnit(3), LayoutUnit(4)));
            CHECK(p->absoluteAnchorRectWithScrollMargin().marginRect == LayoutRect(LayoutUnit(5), LayoutUnit(6), LayoutUnit(7), LayoutUnit(8)));
            CHECK(log.anchorRects == 2);
            CHECK(p->repaintAfterLayoutIfNeeded({ }, RequiresFullRepaint::No, { }, { }));
            CHECK(log.repaintAfterLayout == 1);
            CHECK(p->hasAcceleratedCompositing()); CHECK(log.accelerated == 1);
            auto pseudo = p->resolvePseudoElementStyle({ PseudoElementType::Selection }, &p->style(), &p->style());
            CHECK(pseudo); CHECK(log.pseudo == 1);
            // Detaching paint revokes the capability. The lower entry answers "no paint service"
            // for the compositing query and never calls the detached client again.
            CHECK(fake->detachService(RenderStageKind::Paint) == RenderStageStatus::Ok);
            CHECK(log.paintDetaches == 1);
            CHECK(!p->hasAcceleratedCompositing()); CHECK(log.accelerated == 1);
        }
        CHECK(log.layoutDetaches == 1 && log.styleDetaches == 1 && log.paintDetaches == 1); // Once each, not repeated.
        // The renderer returns to the integrated context while the fake context is still alive: the
        // fake families dropped the cached handles when the renderer left (releaseStageHandles), so
        // the next request binds to the integrated families, not to the fake ones.
        CHECK(fake->isActive());
        CHECK(services->attachRenderer(*p) == RenderStageStatus::Ok);
        auto before = renderElementLayoutCounters();
        auto anchorAfter = p->absoluteAnchorRect();
        CHECK(anchorAfter.size() == downcast<RenderBox>(*p).borderBoxSize()); // The real implementation computes the border box again.
        CHECK(anchorAfter.width() > 0 && anchorAfter != LayoutRect(LayoutUnit(1), LayoutUnit(2), LayoutUnit(3), LayoutUnit(4)));
        CHECK(renderElementLayoutCounters().anchorRects == before.anchorRects + 1);
        CHECK(log.anchorRects == 2); // The fake never hears of it again.
        CHECK(!p->hasAcceleratedCompositing());
    }
    page->layout();
    document = nullptr;
    page = nullptr;
}

static RenderBox* viewBoxRenderer(Document& document, const char* id)
{
    auto element = document.getElementById(WTF::String::fromUTF8(id)); CHECK(element);
    auto* box = dynamicDowncast<RenderBox>(element->renderer()); CHECK(box);
    return box;
}
// G5 V: the view model's three typed families execute the moved bodies (the counters live in the upper
// translation units, so they only move when the lower entry really forwards), the layout service owns the
// initial containing block, the paint service owns the per-view compositor and image quality controller, and a
// revoked service answers "no capability" instead of a stale client.
static void checkFrameViewStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-v";
    const auto layoutStart = frameViewLayoutCounters();
    const auto paintStart = frameViewPaintCounters();
    const auto styleStart = frameViewStyleCounters();
    auto page = engine.createPage("g5-v", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0} #a{width:50px;height:20px;background:#0a0} #t{width:100px;margin:0}</style>"
        "<div id=a>alpha</div><p id=t>text <b id=b>bold</b> end</p>"
        "<div id=pt style='position:absolute;top:0;left:0;width:10px;height:10px;position-try-fallbacks:flip-block'>try</div>", url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);
    auto* view = renderViewOf(*document); CHECK(view);
    CHECK(!view->positionTryBoxes().isEmptyIgnoringNullReferences()); // The box registered itself with the view.
    auto& frameView = view->frameView();

    // 1. Layout service: the view owns no layout objects itself; the service created them when the view was
    //    built, and the moved layout body gave the initial containing block the frame view's size.
    {
        auto built = frameViewLayoutCounters();
        CHECK(built.viewStates > layoutStart.viewStates); // One per RenderView the page built (about:blank and the loaded document).
        CHECK(built.viewLayouts > layoutStart.viewLayouts);
        CHECK(built.layoutDrives > layoutStart.layoutDrives);
        auto& geometry = view->layoutState().geometryForBox(view->initialContainingBlock());
        CHECK(geometry.contentBoxWidth() == 320 && geometry.contentBoxHeight() == 240);
        CHECK(view->viewWidth() == 320 && view->viewHeight() == 240);
        // Both entries reach the service: a style change drives one more RenderView layout and one more driver run.
        auto before = frameViewLayoutCounters();
        document->getElementById(WTF::String::fromUTF8("a"))->setAttribute(HTMLNames::styleAttr, AtomString("width:90px"_s));
        page->layout();
        auto after = frameViewLayoutCounters();
        CHECK(after.layoutDrives > before.layoutDrives);
        CHECK(after.viewLayouts > before.viewLayouts);
        CHECK(viewBoxRenderer(*document, "a")->borderBoxWidth() == 90);
    }

    // 2. Detached inline content is kept by the store that the layout service created, not by the layout context.
    {
        auto before = frameViewLayoutCounters();
        auto t = document->getElementById(WTF::String::fromUTF8("t")); CHECK(t);
        CHECK(!t->remove().hasException());
        page->layout();
        auto after = frameViewLayoutCounters();
        CHECK(after.detachedInlineAppends > before.detachedInlineAppends);
        CHECK(after.detachedInlineStores >= before.detachedInlineStores);
        frameView.layoutContext().deleteDetachedInlineContentNow(); // Drains the store; nothing dangles afterwards.
        page->layout();
    }

    // 3. Paint service: the view paint entries, the frame view paint entry and the per-view state.
    {
        auto before = frameViewPaintCounters();
        CHECK(before.paintStates > paintStart.paintStates); // Created on first use.
        Margen::Bitmap bitmap;
        CHECK(page->paint(bitmap));
        auto after = frameViewPaintCounters();
        CHECK(after.viewPaints > before.viewPaints);
        CHECK(after.contentPaints > before.contentPaints);
        CHECK(after.viewBoxDecorations > before.viewBoxDecorations);
        // The compatibility accessors answer from the one state the service created.
        auto* state = view->paintStateIfAvailable(); CHECK(state);
        CHECK(&view->paintState() == state);
        CHECK(&view->compositor() == &state->compositor());
        CHECK(&view->imageQualityController() == &state->imageQualityController());
        CHECK(!view->usesCompositing()); // The CPU path composites nothing.
        CHECK(frameViewPaintCounters().paintStates == after.paintStates); // No second state.
        // The tiled backing queries go through the paint service and answer "none" on the CPU path.
        auto queries = frameViewPaintCounters().tiledBackingQueries;
        CHECK(!frameView.hasExtendedBackgroundRectForPainting());
        CHECK(frameView.extendedBackgroundRectForPainting().isEmpty());
        CHECK(frameViewPaintCounters().tiledBackingQueries == queries + 2);
    }

    // 4. Style service: a box leaving the position-try set resets the last successful option through the
    //    compose stage (the Styleable is built there); the set itself stays with the view.
    {
        auto before = frameViewStyleCounters();
        CHECK(before.positionOptionResets == styleStart.positionOptionResets);
        auto pt = document->getElementById(WTF::String::fromUTF8("pt")); CHECK(pt);
        CHECK(!pt->remove().hasException());
        page->layout();
        CHECK(frameViewStyleCounters().positionOptionResets == before.positionOptionResets + 1);
        CHECK(view->positionTryBoxes().isEmptyIgnoringNullReferences());
    }

    // 5. Revocation: after the paint service detaches, the cached handle is revoked rather than reused. The
    //    entries that have a truthful answer without a paint service give it; the layout service is untouched.
    {
        auto* services = renderStageServices(*document); CHECK(services);
        CHECK(frameView.paintStageClientIfAvailable());
        CHECK(services->detachService(RenderStageKind::Paint) == RenderStageStatus::Ok);
        CHECK(!frameView.paintStageClientIfAvailable());
        auto queries = frameViewPaintCounters().tiledBackingQueries;
        CHECK(!frameView.hasExtendedBackgroundRectForPainting());
        CHECK(frameView.extendedBackgroundRectForPainting().isEmpty());
        CHECK(frameViewPaintCounters().tiledBackingQueries == queries); // The detached client was never called.
        CHECK(frameView.layoutStageClientIfAvailable());
        CHECK(frameView.styleStageClientIfAvailable());
    }
    document = nullptr;
    page = nullptr;
}

// ---- G5 B1: the RenderBox stage families -----------------------------------------------------------
// The fake clients answer with values the real implementations never produce (and log each call),
// so a lower entry that stops dispatching, or dispatches to a stale handle, changes an observable
// result. The integrated counters live in the upper translation units, so they only move when the
// lower entry really forwards.
struct FakeBoxLog {
    unsigned layout { 0 }, width { 0 }, height { 0 }, available { 0 }, point { 0 }, overflow { 0 }, contributions { 0 };
    unsigned firstPage { 0 }, floats { 0 }, outOfFlow { 0 }, styleNotifications { 0 }, stretch { 0 };
    unsigned decorations { 0 }, masks { 0 }, clippingMasks { 0 }, maskClipRects { 0 }, images { 0 }, opacity { 0 }, compositor { 0 }, clipHits { 0 };
    unsigned layoutDetaches { 0 }, paintDetaches { 0 };
};
class FakeBoxLayout final : public RenderBoxLayoutClient, public RefCounted<FakeBoxLayout> {
public:
    explicit FakeBoxLayout(FakeBoxLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.layoutDetaches; }
    void layout(RenderBox&) final { ++m_log.layout; }
    void updateLogicalWidth(RenderBox&) final { ++m_log.width; }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderBox&, LayoutUnit, LayoutUnit) final { ++m_log.height; return { LayoutUnit(77), LayoutUnit(), { } }; }
    LayoutUnit availableLogicalHeight(const RenderBox&, AvailableLogicalHeightType) final { ++m_log.available; return LayoutUnit(1234); }
    PositionWithAffinity positionForPoint(RenderBox&, const LayoutPoint&, HitTestSource, const RenderFragmentContainer*) final { ++m_log.point; return { }; }
    void addOverflowFromInFlowChildren(RenderBox&, OptionSet<RenderBox::ComputeOverflowOptions>) final { ++m_log.overflow; }
    bool shouldResetLogicalHeightBeforeLayout(const RenderBox&) final { return true; }
    void computeIntrinsicLogicalWidthContributions(RenderBox&) final { ++m_log.contributions; }
    LayoutUnit offsetFromLogicalTopOfFirstPage(const RenderBox&) final { ++m_log.firstPage; return LayoutUnit(555); }
    void removeFloatingOrOutOfFlowChildFromBlockLists(RenderBox&) final { ++m_log.floats; }
    void updateFloatPainterAfterSelfPaintingLayerChange(RenderBox&) final { ++m_log.floats; }
    LayoutUnit outOfFlowContainingInlineSize(const RenderBox&) final { ++m_log.outOfFlow; return LayoutUnit(321); }
    bool hasStretchedLogicalHeight(const RenderBox&) final { ++m_log.stretch; return false; }
    bool percentageLogicalHeightIsResolvable(const RenderBox&) final { ++m_log.height; return true; }
    bool shouldComputeLogicalHeightFromAspectRatio(const RenderBox&) final { ++m_log.height; return false; }
    bool sizesLogicalWidthToFitContent(const RenderBox&) final { ++m_log.width; return false; }
    LayoutUnit containingBlockLogicalHeightForContent(const RenderBox&, AvailableLogicalHeightType) final { ++m_log.height; return { }; }
    void flexItemWillBeRemoved(RenderBox&) final { ++m_log.styleNotifications; }
    void removePercentHeightDescendant(RenderBox&) final { ++m_log.styleNotifications; }
    void clearPercentHeightDescendantsAfterWritingModeChange(RenderBox&) final { ++m_log.styleNotifications; }
    void updateShapeOutsideInfoAfterStyleChange(RenderBox&, const Style::ComputedStyle&, const Style::ComputedStyle*, Style::Difference) final { ++m_log.styleNotifications; }
    void updateGridPositionAfterStyleChange(RenderBox&, const Style::ComputedStyle&, const Style::ComputedStyle*) final { ++m_log.styleNotifications; }
private:
    FakeBoxLog& m_log;
};
class FakeBoxPaint final : public RenderBoxPaintClient, public RefCounted<FakeBoxPaint> {
public:
    explicit FakeBoxPaint(FakeBoxLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.paintDetaches; }
    void paintBoxDecorations(RenderBox&, PaintInfo&, const LayoutPoint&) final { ++m_log.decorations; }
    void paintMask(RenderBox&, PaintInfo&, const LayoutPoint&) final { ++m_log.masks; }
    void paintClippingMask(RenderBox&, PaintInfo&, const LayoutPoint&) final { ++m_log.clippingMasks; }
    LayoutRect maskClipRect(RenderBox&, const LayoutPoint&) final { ++m_log.maskClipRects; return LayoutRect(LayoutUnit(3), LayoutUnit(4), LayoutUnit(5), LayoutUnit(6)); }
    void imageChanged(RenderBox&, WrappedImagePtr, const IntRect*) final { ++m_log.images; }
    bool backgroundIsKnownToBeOpaqueInRect(const RenderBox&, const LayoutRect&) final { ++m_log.opacity; return true; }
    bool foregroundIsKnownToBeOpaqueInRect(const RenderBox&, const LayoutRect&, unsigned) final { ++m_log.opacity; return true; }
    bool computeBackgroundIsKnownToBeObscured(RenderBox&, const LayoutPoint&) final { ++m_log.opacity; return true; }
    bool hitTestReferenceClipContent(const RenderBox&, Element&, const LayoutPoint&) final { ++m_log.clipHits; return false; }
    Vector<uint8_t> shapeImageAlpha(const RenderBox&, const Style::Image&, const FloatSize&, const IntSize&) final { return { }; }
    void rootLayerConfigurationChanged(RenderBox&) final { ++m_log.compositor; }
    void rootOrBodyStyleChanged(RenderBox&, const Style::ComputedStyle*) final { ++m_log.compositor; }
private:
    FakeBoxLog& m_log;
};
// Runs the body in a forked child and reports whether it stopped with a crash signal (the explicit capability
// assertions). A timeout (SIGALRM) or a normal exit is not a crash.
template<typename Body> static bool crashesWhen(Body&& body)
{
    std::fflush(nullptr);
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        rlimit noCore { 0, 0 };
        setrlimit(RLIMIT_CORE, &noCore);
        alarm(60);
        body();
        _exit(0);
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    return WIFSIGNALED(status) && WTERMSIG(status) != SIGALRM;
}

void checkRenderBoxModelStages(Margen::Engine&);
void checkRendererFamilyStages(Margen::Engine&);
void checkLineLayoutStages(Margen::Engine&);

static void checkRenderBoxStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-b1";
    auto page = engine.createPage("g5-b1", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0} #a{width:50px;height:20px;background:#00f} #t{width:30px;height:10px} #fl{float:left;width:20px;height:20px;background:#0f0}"
        " #abs{position:absolute;left:10px;top:5px;width:30px;height:10px} #r{position:relative;width:100px;height:40px}</style>"
        "<svg width=0 height=0><clipPath id=c><rect width=20 height=10></rect></clipPath></svg><div id=cp style=\"width:50px;height:30px;clip-path:url(#c)\">clip</div><div id=fx style=\"display:flex;width:200px;height:100px\"><div id=fi style=\"aspect-ratio:1/1;width:20px\"></div></div><div id=mk style=\"width:40px;height:20px;background:#f00;mask-image:linear-gradient(#000,#fff)\"></div><div id=a>alpha</div><div id=t>transparent</div><div id=r><div id=fl></div><div id=abs></div></div>", url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);

    // 1. Integrated stages: the real families execute the moved bodies and count them.
    {
        auto layoutBefore = renderBoxLayoutCounters();
        auto paintBefore = renderBoxPaintCounters();
        auto* a = viewBoxRenderer(*document, "a");
        CHECK(a->borderBoxWidth() == 50 && a->borderBoxHeight() == 20);
        document->getElementById(WTF::String::fromUTF8("a"))->setAttribute(HTMLNames::styleAttr, AtomString("width:90px;height:35px"_s));
        page->layout();
        auto layoutAfter = renderBoxLayoutCounters();
        // Width and height come from the new style through the moved width/height computations.
        CHECK(a->borderBoxWidth() == 90 && a->borderBoxHeight() == 35);
        CHECK(layoutAfter.logicalWidth > layoutBefore.logicalWidth);
        CHECK(layoutAfter.logicalHeight > layoutBefore.logicalHeight);
        // An out-of-flow box resolves its containing block through the layout client: the relative parent is 100px wide.
        auto* abs = viewBoxRenderer(*document, "abs");
        auto floatsBefore = renderBoxLayoutCounters().floatsAndOutOfFlow;
        CHECK(abs->containingBlockLogicalWidthForContent() == 100);
        CHECK(renderBoxLayoutCounters().floatsAndOutOfFlow == floatsBefore + 1);
        // The float painter update (called by RenderLayer) reaches the layout stage.
        auto floatsBefore2 = renderBoxLayoutCounters().floatsAndOutOfFlow;
        viewBoxRenderer(*document, "fl")->updateFloatPainterAfterSelfPaintingLayerChange();
        CHECK(renderBoxLayoutCounters().floatsAndOutOfFlow == floatsBefore2 + 1);
        // Shape-outside information is owned by the layout stage: created by the style change, removed by the next one.
        auto* fl = viewBoxRenderer(*document, "fl");
        CHECK(!fl->shapeOutsideInfo());
        auto notificationsBefore = renderBoxLayoutCounters().styleNotifications;
        document->getElementById(WTF::String::fromUTF8("fl"))->setAttribute(HTMLNames::styleAttr, AtomString("shape-outside:circle(50%)"_s));
        page->layout();
        CHECK(fl->shapeOutsideInfo());
        CHECK(renderBoxLayoutCounters().styleNotifications > notificationsBefore);
        document->getElementById(WTF::String::fromUTF8("fl"))->setAttribute(HTMLNames::styleAttr, AtomString("shape-outside:none"_s));
        page->layout();
        CHECK(!fl->shapeOutsideInfo());
        // Paint: decorations reach the paint family; opacity queries answer from the real background state.
        Margen::Bitmap bitmap;
        CHECK(page->paint(bitmap));
        CHECK(renderBoxPaintCounters().decorations > paintBefore.decorations);
        CHECK(renderBoxPaintCounters().masks > paintBefore.masks); // The masked box paints its mask through the paint family.
        // The mask area is a paint-family operation that RenderLayer reaches through the lower forwarding entry.
        auto* mk = viewBoxRenderer(*document, "mk");
        auto maskClipBefore = renderBoxPaintCounters().maskClipRects;
        CHECK(mk->maskClipRect(LayoutPoint()) == LayoutRect(0, 0, 40, 20));
        CHECK(renderBoxPaintCounters().maskClipRects == maskClipBefore + 1);
        auto opacityBefore = renderBoxPaintCounters().opacityQueries;
        CHECK(a->backgroundIsKnownToBeOpaqueInRect(a->borderBoxRect()) == true); // Opaque blue background.
        auto* t = viewBoxRenderer(*document, "t");
        CHECK(!t->backgroundIsKnownToBeOpaqueInRect(t->borderBoxRect())); // No background at all.
        CHECK(fl->backgroundIsKnownToBeOpaqueInRect(fl->borderBoxRect()) == true); // Opaque green float.
        CHECK(renderBoxPaintCounters().opacityQueries == opacityBefore + 3);
        // The content-width invalidation of an aspect-ratio flex item asks the layout stage whether the container stretches it.
        auto* fi = viewBoxRenderer(*document, "fi");
        auto stretchBefore = renderBoxLayoutCounters().stretchQueries;
        CHECK(fi->shouldInvalidateContentWidths() == true);
        CHECK(renderBoxLayoutCounters().stretchQueries == stretchBefore + 1);
        // A clip-path reference is evaluated by the paint stage against the SVG clip content.
        auto* cp = viewBoxRenderer(*document, "cp");
        LayoutPoint rootOffset { };
        auto clipBefore = renderBoxPaintCounters().clipHitTests;
        CHECK(cp->hitTestClipPath(HitTestLocation { LayoutPoint(5, 5) + toLayoutSize(LayoutPoint(cp->x(), cp->y())) }, rootOffset) == true);
        CHECK(cp->hitTestClipPath(HitTestLocation { LayoutPoint(40, 25) + toLayoutSize(LayoutPoint(cp->x(), cp->y())) }, rootOffset) == false);
        CHECK(renderBoxPaintCounters().clipHitTests == clipBefore + 2);
    }

    // 2. Explicit context with fake families: dispatch, the answers come from the fakes, and
    //    detaching a service revokes the cached handle instead of reusing it.
    {
        auto* box = viewBoxRenderer(*document, "t");
        auto* abs = viewBoxRenderer(*document, "abs");
        auto* cp = viewBoxRenderer(*document, "cp");
        auto* fi = viewBoxRenderer(*document, "fi");
        auto* services = renderStageServices(*document); CHECK(services);
        services->detachRenderer(*fi);
        services->detachRenderer(*box);
        services->detachRenderer(*abs);
        services->detachRenderer(*cp);
        FakeBoxLog log;
        unsigned runs = 0;
        auto fake = RenderStageServices::create();
        CHECK(fake->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Ok);
        CHECK(fake->installPaint(adoptRef(*new ProbePaint)) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderBoxLayoutClient>(adoptRef(*new FakeBoxLayout(log)), RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderBoxPaintClient>(adoptRef(*new FakeBoxPaint(log)), RenderStageKind::Paint) == RenderStageStatus::Ok);
        {
            RenderStageRendererBinding binding(fake, *box);
            RenderStageRendererBinding absBinding(fake, *abs);
            RenderStageRendererBinding cpBinding(fake, *cp);
            RenderStageRendererBinding fiBinding(fake, *fi);
            // layout() and the three paint entries execute only in the fake family: a lower entry that bypasses its client
            // runs the real body instead and leaves the fake log at zero.
            box->RenderBox::layout();
            CHECK(log.layout == 1);
            {
                NullGraphicsContext context;
                PaintInfo paintInfo(context, LayoutRect(0, 0, 100, 100), PaintPhase::BlockBackground, { });
                box->RenderBox::paintBoxDecorations(paintInfo, LayoutPoint());
                CHECK(log.decorations == 1 && log.masks == 0 && log.clippingMasks == 0);
                box->RenderBox::paintMask(paintInfo, LayoutPoint());
                CHECK(log.decorations == 1 && log.masks == 1 && log.clippingMasks == 0);
                box->RenderBox::paintClippingMask(paintInfo, LayoutPoint());
                CHECK(log.decorations == 1 && log.masks == 1 && log.clippingMasks == 1);
            }
            box->RenderBox::updateLogicalWidth();
            CHECK(log.width == 1);
            CHECK(box->RenderBox::computeLogicalHeight(LayoutUnit(1), LayoutUnit(2)).extent == 77);
            CHECK(log.height == 1);
            CHECK(box->RenderBox::availableLogicalHeight(AvailableLogicalHeightType::ExcludeMarginBorderPadding) == 1234);
            CHECK(log.available == 1);
            CHECK(box->RenderBox::offsetFromLogicalTopOfFirstPage() == 555);
            CHECK(log.firstPage == 1);
            CHECK(box->RenderBox::positionForPoint(LayoutPoint(), HitTestSource::User, nullptr).position().isNull());
            CHECK(log.point == 1);
            box->RenderBox::addOverflowFromInFlowChildren();
            CHECK(log.overflow == 1);
            CHECK(abs->containingBlockLogicalWidthForContent() == 321);
            CHECK(log.outOfFlow == 1);
            box->removeFloatingOrOutOfFlowChildFromBlockLists();
            CHECK(log.floats == 1);
            box->updateFloatPainterAfterSelfPaintingLayerChange();
            CHECK(log.floats == 2);
            CHECK(box->RenderBox::backgroundIsKnownToBeOpaqueInRect(box->borderBoxRect()) == true); // The real answer is false: this box has no background.
            CHECK(log.opacity == 1);
            CHECK(box->maskClipRect(LayoutPoint()) == LayoutRect(3, 4, 5, 6)); // The real answer is the empty rect: this box has no mask.
            CHECK(log.maskClipRects == 1);
            box->RenderBox::imageChanged(nullptr, nullptr);
            CHECK(log.images == 1);
            CHECK(fi->shouldInvalidateContentWidths() == false); // The real answer is true: the fake layout client answers.
            CHECK(log.stretch == 1);
            LayoutPoint inside { LayoutPoint(5, 5) + toLayoutSize(LayoutPoint(cp->x(), cp->y())) };
            LayoutPoint rootOffset { };
            CHECK(cp->hitTestClipPath(HitTestLocation { inside }, rootOffset) == false); // The real answer is true at this point.
            CHECK(log.clipHits == 1);
            // Detaching paint revokes the capability. Notification entries answer "no paint service" and never call the
            // detached client again.
            CHECK(fake->detachService(RenderStageKind::Paint) == RenderStageStatus::Ok);
            CHECK(log.paintDetaches == 4);
            box->RenderBox::imageChanged(nullptr, nullptr);
            CHECK(log.images == 1);
            LayoutPoint outside { LayoutPoint(40, 25) + toLayoutSize(LayoutPoint(cp->x(), cp->y())) };
            CHECK(cp->hitTestClipPath(HitTestLocation { outside }, rootOffset) == true); // No paint service: the reference does not clip.
            CHECK(log.clipHits == 1);
            CHECK(fake->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
            CHECK(log.layoutDetaches == 4);
            CHECK(fake->wasDetached(RenderStageKind::Layout));
            // The float and out-of-flow lists are layout state that this renderer may still be in; with the layout service
            // detached nothing can maintain them, so the entries stop instead of silently leaving a dangling list entry.
            CHECK(crashesWhen([&] { box->removeFloatingOrOutOfFlowChildFromBlockLists(); }));
            CHECK(crashesWhen([&] { box->updateFloatPainterAfterSelfPaintingLayerChange(); }));
            CHECK(log.floats == 2);
            CHECK(fi->shouldInvalidateContentWidths() == false); // No layout service: nothing is stretched, and the fake is not asked again.
            CHECK(log.stretch == 1);
        }
        CHECK(log.layoutDetaches == 4 && log.paintDetaches == 4); // Once per renderer, not repeated.
        // The renderers return to the integrated context while the fake context is still alive: the fake families
        // dropped the cached handles when the renderers left, so the next request binds to the integrated families.
        CHECK(fake->isActive());
        CHECK(services->attachRenderer(*box) == RenderStageStatus::Ok);
        CHECK(services->attachRenderer(*abs) == RenderStageStatus::Ok);
        CHECK(services->attachRenderer(*cp) == RenderStageStatus::Ok);
        CHECK(services->attachRenderer(*fi) == RenderStageStatus::Ok);
        auto before = renderBoxLayoutCounters();
        auto beforeIntegratedHeight = box->RenderBox::computeLogicalHeight(LayoutUnit(1), LayoutUnit(2)).extent;
        CHECK(beforeIntegratedHeight != 77); // The real implementation computes the height of the box again.
        CHECK(renderBoxLayoutCounters().logicalHeight == before.logicalHeight + 1);
        CHECK(abs->containingBlockLogicalWidthForContent() == 100);
        CHECK(log.height == 1 && log.outOfFlow == 1); // The fake never hears of it again.
        CHECK(!box->RenderBox::backgroundIsKnownToBeOpaqueInRect(box->borderBoxRect()));
        CHECK(log.opacity == 1);
        CHECK(box->maskClipRect(LayoutPoint()).isEmpty() && log.maskClipRects == 1); // The integrated paint family answers again.
        CHECK(fi->shouldInvalidateContentWidths() == true); // The integrated layout family answers again.
        CHECK(log.stretch == 1);
        LayoutPoint rootOffsetAfter { };
        CHECK(cp->hitTestClipPath(HitTestLocation { LayoutPoint(40, 25) + toLayoutSize(LayoutPoint(cp->x(), cp->y())) }, rootOffsetAfter) == false); // The integrated paint family answers again.
        CHECK(log.clipHits == 1);
    }

    // 3. A context that never had a layout service has no float or out-of-flow lists: the same entries answer with
    //    nothing to do (no crash, and no layout family is asked), unlike the detached case above.
    {
        auto* fl = viewBoxRenderer(*document, "fl");
        auto* services = renderStageServices(*document); CHECK(services);
        services->detachRenderer(*fl);
        auto paintOnly = RenderStageServices::create();
        CHECK(paintOnly->installPaint(adoptRef(*new ProbePaint)) == RenderStageStatus::Ok);
        {
            RenderStageRendererBinding binding(paintOnly, *fl);
            CHECK(!paintOnly->wasDetached(RenderStageKind::Layout));
            fl->removeFloatingOrOutOfFlowChildFromBlockLists();
            fl->updateFloatPainterAfterSelfPaintingLayerChange();
            CHECK(!crashesWhen([&] { fl->removeFloatingOrOutOfFlowChildFromBlockLists(); }));
            CHECK(!crashesWhen([&] { fl->updateFloatPainterAfterSelfPaintingLayerChange(); }));
        }
        CHECK(services->attachRenderer(*fl) == RenderStageStatus::Ok);
    }
    page->layout();
    document = nullptr;
    page = nullptr;
}

// G5 I1: text can be attached to a tree and edited there before the tree has a layout engine. The layout work
// such text owes (the glyph measurement of its first style, the fit of combined vertical text) is done by layout
// when it first uses the text, and the result is what text gets that had layout from the start. A renderer is
// taken to a context of its own with no layout service to stand for such a tree, and returned afterwards.
static bool sameMeasurementState(const RenderText& a, const RenderText& b)
{
    return a.canUseSimplifiedTextMeasuring() == b.canUseSimplifiedTextMeasuring()
        && a.hasPositionDependentContentWidth() == b.hasPositionDependentContentWidth()
        && a.hasStrongDirectionalityContent() == b.hasStrongDirectionalityContent();
}

static void checkTreeOnlyTextAttachment(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-i1";
    auto page = engine.createPage("g5-i1", 320, 240); CHECK(page);
    CHECK(page->loadHTML(
        "<!doctype html>"
        "<div id=plain style='white-space:pre'></div>"
        "<div id=vertical style='font:16px monospace;writing-mode:vertical-rl;text-combine-upright:all;inline-size:100px'></div>"
        "<div id=normal style='font:16px monospace;writing-mode:vertical-rl;text-combine-upright:all;inline-size:100px;block-size:40px'></div>",
        url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);
    auto* view = renderViewOf(*document); CHECK(view);
    auto* integrated = renderStageServices(*document); CHECK(integrated);
    auto* plainParent = viewBoxRenderer(*document, "plain");
    auto* verticalParent = viewBoxRenderer(*document, "vertical");
    auto* normalParent = viewBoxRenderer(*document, "normal");

    // The parents stay in the integrated context. Marking them first means that a child with no layout service
    // finds a dirty parent when it is attached and has no layout to schedule.
    plainParent->setChildNeedsLayout();
    verticalParent->setChildNeedsLayout();
    normalParent->setChildNeedsLayout();
    CHECK(plainParent->normalChildNeedsLayout() && verticalParent->normalChildNeedsLayout() && normalParent->normalChildNeedsLayout());

    // 1. Attach and edit with no layout service, then install one on the same context.
    auto measuredRenderer = createRenderer<RenderText>(RenderObject::Type::Text, *document, "a\tb"_s);
    auto editedRenderer = createRenderer<RenderText>(RenderObject::Type::Text, *document, "ab"_s);
    auto combinedNode = Text::create(*document, "1"_s);
    auto combinedRenderer = createRenderer<RenderCombineText>(combinedNode.get(), combinedNode->data());
    auto& measured = *measuredRenderer;
    auto& edited = *editedRenderer;
    auto& combined = *combinedRenderer;
    auto bare = RenderStageServices::create();
    integrated->detachRenderer(measured);
    integrated->detachRenderer(edited);
    integrated->detachRenderer(combined);
    {
        RenderStageRendererBinding measuredBinding(bare, measured);
        RenderStageRendererBinding editedBinding(bare, edited);
        RenderStageRendererBinding combinedBinding(bare, combined);
        {
            RenderTreeBuilder builder(*view);
            builder.attach(*plainParent, WTF::move(measuredRenderer));
            builder.attach(*plainParent, WTF::move(editedRenderer));
            builder.attach(*verticalParent, WTF::move(combinedRenderer));
        }
        CHECK(renderStageServices(measured) == bare.ptr() && renderStageServices(combined) == bare.ptr());
        CHECK(bare->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
        CHECK(measured.parent() == plainParent && edited.parent() == plainParent && combined.parent() == verticalParent);
        edited.setText("a\tb"_s);
        CHECK(edited.text() == "a\tb"_s);
        combined.setText("2"_s);
        CHECK(combined.text() == "2"_s);
        // Nothing was measured or fitted.
        CHECK(!measured.canUseSimplifiedTextMeasuring() && !measured.hasPositionDependentContentWidth() && !measured.hasStrongDirectionalityContent());
        CHECK(!edited.canUseSimplifiedTextMeasuring() && !edited.hasPositionDependentContentWidth() && !edited.hasStrongDirectionalityContent());
        CHECK(!combined.isCombined());
        CHECK(measured.needsLayout() && edited.needsLayout() && combined.needsLayout());

        // The layout service arrives without another style notification. The first measurement of the unedited
        // text runs the glyph measurement it owes, with no layout box involved.
        unsigned runs = 0;
        CHECK(bare->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Ok);
        CHECK(!bare->family<InlineRendererLayoutClient>());
        installInlineRendererLayoutFamily(bare);
        CHECK(measured.width(0, measured.length(), 0.f) > 0);
        CHECK(!measured.layoutBox());
        CHECK(measured.canUseSimplifiedTextMeasuring() && measured.hasStrongDirectionalityContent());
        CHECK(measured.hasPositionDependentContentWidth().value_or(false)); // The tab.
        // The edit replaced the text that the first style would have measured, so nothing is owed for it,
        // exactly as an edit discards a measurement that already ran.
        CHECK(edited.width(0, edited.length(), 0.f) > 0);
        CHECK(!edited.canUseSimplifiedTextMeasuring() && !edited.hasPositionDependentContentWidth() && !edited.hasStrongDirectionalityContent());
        CHECK(!combined.isCombined()); // Not used yet.
        CHECK(bare->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(bare->wasDetached(RenderStageKind::Layout));
        CHECK(!bare->family<InlineRendererLayoutClient>());
    }
    CHECK(integrated->attachRenderer(measured) == RenderStageStatus::Ok);
    CHECK(integrated->attachRenderer(edited) == RenderStageStatus::Ok);
    CHECK(integrated->attachRenderer(combined) == RenderStageStatus::Ok);

    // The same two histories with the layout service present from the start end in the same state.
    auto eagerMeasuredRenderer = createRenderer<RenderText>(RenderObject::Type::Text, *document, "a\tb"_s);
    auto eagerEditedRenderer = createRenderer<RenderText>(RenderObject::Type::Text, *document, "ab"_s);
    auto& eagerMeasured = *eagerMeasuredRenderer;
    auto& eagerEdited = *eagerEditedRenderer;
    {
        RenderTreeBuilder builder(*view);
        builder.attach(*plainParent, WTF::move(eagerMeasuredRenderer));
        builder.attach(*plainParent, WTF::move(eagerEditedRenderer));
    }
    eagerEdited.setText("a\tb"_s);
    CHECK(sameMeasurementState(measured, eagerMeasured));
    CHECK(sameMeasurementState(edited, eagerEdited));

    // 2. Combined text queried directly, before any layout box exists. Each query gets a renderer of its own
    //    that was attached and edited with no layout service, so that no earlier query has fitted it, and must
    //    answer what the renderer answers that was fitted when it was attached.
    {
        RenderTreeBuilder builder(*view);
        auto eagerNode = Text::create(*document, "12"_s);
        auto eagerRenderer = createRenderer<RenderCombineText>(eagerNode.get(), eagerNode->data());
        auto& eager = *eagerRenderer;
        builder.attach(*verticalParent, WTF::move(eagerRenderer));
        CHECK(eager.isCombined() && eager.length() == 1);
        CHECK(eager.lastCharacterIndexStrippingSpaces() == 0);

        auto checkDirectQuery = [&](auto query) {
            auto deferredNode = Text::create(*document, "1"_s);
            auto renderer = createRenderer<RenderCombineText>(deferredNode.get(), deferredNode->data());
            auto& deferred = *renderer;
            auto treeOnly = RenderStageServices::create();
            integrated->detachRenderer(deferred);
            {
                RenderStageRendererBinding binding(treeOnly, deferred);
                builder.attach(*verticalParent, WTF::move(renderer));
                deferred.setTextWithOffset("12"_s, 1);
                CHECK(!deferred.isCombined() && deferred.text() == "12"_s);
            }
            CHECK(integrated->attachRenderer(deferred) == RenderStageStatus::Ok);
            CHECK(!deferred.layoutBox() && !deferred.isCombined());
            CHECK(query(deferred) == query(eager));
            CHECK(!deferred.layoutBox() && deferred.isCombined());
            CHECK(deferred.length() == 1 && deferred.combinedStringForRendering() == "12"_s);
            CHECK(deferred.maxLogicalWidth() == eager.maxLogicalWidth());
            CHECK(deferred.minLogicalWidth() == eager.minLogicalWidth());
            builder.destroy(deferred);
        };
        checkDirectQuery([](auto& renderer) { return renderer.firstCharacterIndexStrippingSpaces(); });
        checkDirectQuery([](auto& renderer) { return renderer.lastCharacterIndexStrippingSpaces(); });
        checkDirectQuery([](auto& renderer) { return renderer.hangablePunctuationStartWidth(0); });
        checkDirectQuery([](auto& renderer) { return renderer.hangablePunctuationEndWidth(0); });
        checkDirectQuery([](auto& renderer) { return renderer.maxLogicalWidth(); });
        checkDirectQuery([](auto& renderer) { return renderer.minLogicalWidth(); });
        checkDirectQuery([](auto& renderer) { return renderer.width(0, renderer.length(), 0.f); });
        // The caller takes the length before the query fits the text: the range is the one of the unfitted text.
        checkDirectQuery([](auto& renderer) { return renderer.width(0, renderer.length(), renderer.originalFont(), 0.f); });
        checkDirectQuery([](auto& renderer) { return renderer.width(1, renderer.length() - 1, renderer.originalFont(), 0.f); });
        checkDirectQuery([](auto& renderer) {
            bool stripFrontSpaces = false;
            return renderer.trimmedIntrinsicLogicalWidths(0, stripFrontSpaces).max;
        });
        builder.destroy(eager);
    }

    // 3. Intrinsic sizing is the first use: it builds the layout boxes, and the box must copy the fitted text.
    CHECK(!combined.layoutBox() && !combined.isCombined());
    auto [minWidth, maxWidth] = verticalParent->computeIntrinsicLogicalWidths();
    CHECK(maxWidth >= minWidth && maxWidth > 0);
    CHECK(combined.isCombined() && combined.combinedStringForRendering() == "2"_s);
    CHECK(combined.layoutBox() && combined.layoutBox()->isCombined());
    CHECK(combined.layoutBox()->content() == "2"_s);

    // 4. Layout is the first use: a block of fixed size is laid out with no intrinsic width query. The fit marks
    //    the renderer for layout, and the same layout pass must leave it clean.
    auto normalNode = Text::create(*document, "12"_s);
    auto normalRenderer = createRenderer<RenderCombineText>(normalNode.get(), normalNode->data());
    auto& normal = *normalRenderer;
    integrated->detachRenderer(normal);
    {
        auto treeOnly = RenderStageServices::create();
        RenderStageRendererBinding binding(treeOnly, normal);
        RenderTreeBuilder builder(*view);
        builder.attach(*normalParent, WTF::move(normalRenderer));
    }
    CHECK(integrated->attachRenderer(normal) == RenderStageStatus::Ok);
    CHECK(normal.needsLayout() && !normal.layoutBox() && !normal.isCombined());
    page->layout();
    CHECK(!normal.needsLayout());
    CHECK(normal.isCombined() && normal.combinedStringForRendering() == "12"_s);
    CHECK(normal.lastCharacterIndexStrippingSpaces() == 0);
    CHECK(normal.layoutBox() && normal.layoutBox()->isCombined());
    CHECK(normal.layoutBox()->content() == "12"_s);
    // The same layout covered the other two blocks.
    CHECK(!measured.needsLayout() && !edited.needsLayout() && !combined.needsLayout());
    CHECK(measured.layoutBox() && edited.layoutBox());
    CHECK(sameMeasurementState(measured, eagerMeasured));
    CHECK(sameMeasurementState(edited, eagerEdited));
    CHECK(edited.hasPositionDependentContentWidth().value_or(false));
    CHECK(combined.isCombined() && combined.layoutBox() && combined.layoutBox()->isCombined());

    // 5. A block that has lines. Text with a layout service joins them as on main: its box is made before the
    //    first style notification fits the text, so the combined flag of that box is main's to decide and is not
    //    checked here.
    auto& block = downcast<RenderBlockFlow>(*normalParent);
    CHECK(!block.needsLayout() && block.inlineLayout() && block.firstChild() == &normal);
    auto insertedNode = Text::create(*document, "34"_s);
    auto insertedRenderer = createRenderer<RenderCombineText>(insertedNode.get(), insertedNode->data());
    auto& inserted = *insertedRenderer;
    CHECK(renderStageServices(inserted) == integrated);
    {
        RenderTreeBuilder builder(*view);
        builder.attach(block, WTF::move(insertedRenderer));
    }
    CHECK(inserted.previousSibling() == &normal && inserted.needsLayout());
    CHECK(inserted.isCombined() && inserted.combinedStringForRendering() == "34"_s);
    page->layout();
    CHECK(!inserted.needsLayout() && !normal.needsLayout());
    CHECK(inserted.isCombined() && inserted.layoutBox() && inserted.layoutBox()->content() == "34"_s);
    CHECK(normal.layoutBox() && normal.layoutBox()->isCombined() && normal.layoutBox()->content() == "12"_s);

    //    Text with no layout service cannot join the lines: the block drops them, the text is attached and
    //    edited as in an empty block, and the next layout rebuilds every box from the fitted renderers.
    CHECK(block.inlineLayout());
    block.setChildNeedsLayout();
    auto lateNode = Text::create(*document, "5"_s);
    auto lateRenderer = createRenderer<RenderCombineText>(lateNode.get(), lateNode->data());
    auto& late = *lateRenderer;
    integrated->detachRenderer(late);
    {
        auto treeOnly = RenderStageServices::create();
        RenderStageRendererBinding binding(treeOnly, late);
        RenderTreeBuilder builder(*view);
        builder.attach(block, WTF::move(lateRenderer));
        CHECK(late.previousSibling() == &inserted);
        CHECK(!block.inlineLayout() && !late.layoutBox());
        late.setTextWithOffset("56"_s, 1);
        CHECK(!late.isCombined() && late.text() == "56"_s);
    }
    CHECK(integrated->attachRenderer(late) == RenderStageStatus::Ok);
    page->layout();
    CHECK(!late.needsLayout() && late.isCombined() && late.combinedStringForRendering() == "56"_s);
    CHECK(late.layoutBox() && late.layoutBox()->isCombined() && late.layoutBox()->content() == "56"_s);
    CHECK(inserted.layoutBox() && inserted.layoutBox()->isCombined() && inserted.layoutBox()->content() == "34"_s);
    CHECK(normal.layoutBox() && normal.layoutBox()->isCombined() && normal.layoutBox()->content() == "12"_s);

    // The template that measures a word with its trailing space is layout's: instantiate it outside RenderTextLayout.cpp.
    WordTrailingSpace trailingSpace(measured.style(), false);
    SingleThreadWeakHashSet<const Font> fallbackFonts;
    CHECK(RenderText::measureTextConsideringPossibleTrailingSpace(true, 1, 2, trailingSpace, fallbackFonts, [](unsigned from, unsigned length) {
        CHECK(from == 1 && length == 2);
        return 12.f;
    }) == 12.f);

    RenderTreeBuilder builder(*view);
    builder.destroy(late);
    builder.destroy(inserted);
    builder.destroy(normal);
    builder.destroy(combined);
    builder.destroy(eagerEdited);
    builder.destroy(eagerMeasured);
    builder.destroy(edited);
    builder.destroy(measured);
}

// Render tree v1: the tree half on real pages.
//
// The pages and WebKit's render tree dumps of them are in render-tree-dumps/ (see its README.md). The program runs from
// the root of the engine tree, where the crates' native/Source is reassembled into webkit/Source.
static const char renderTreeDumps[] = "webkit/Source/Margen/render-tree-dumps/";

static std::string readFile(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return { };
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

// The renderer tree of a render tree dump, line by line: each renderer's name, flags and node, and each layer, with the
// indentation that gives the nesting. The geometry ("at (x,y) size WxH", the text runs and what follows them) is left
// out: it is the layout engine's answer and depends on the fonts, and WebKit's dumps were made on macOS.
static std::vector<std::string> rendererTree(const std::string& dump)
{
    std::vector<std::string> lines;
    std::istringstream input(dump);
    for (std::string line; std::getline(input, line);) {
        auto start = line.find_first_not_of(' ');
        if (start == std::string::npos)
            continue;
        auto indent = line.substr(0, start);
        auto text = line.substr(start);
        if (text.starts_with("text run at "))
            continue;
        if (text.starts_with("layer at ")) {
            lines.push_back(indent + "layer");
            continue;
        }
        if (text.starts_with("Render")) {
            if (auto at = text.find(" at ("); at != std::string::npos)
                text.resize(at);
        }
        while (!text.empty() && (text.back() == ' ' || text.back() == '\r'))
            text.pop_back();
        lines.push_back(indent + text);
    }
    return lines;
}

static std::string renderTreeAsText(Document& document)
{
    CHECK(document.frame());
    auto dump = externalRepresentation(document.frame()).utf8();
    return std::string(dump.data(), dump.length());
}

// Every page of render-tree-dumps/tests.txt is loaded at WebKit's test size (800x600) and laid out; the renderer tree of
// its dump must equal the one of WebKit's dump, line for line. All differences are printed before the check fails.
static void checkRenderTreeDumps(Margen::Engine& engine)
{
    std::string root = renderTreeDumps;
    auto list = readFile(root + "tests.txt");
    CHECK(!list.empty());
    unsigned compared = 0;
    unsigned failed = 0;
    std::istringstream tests(list);
    for (std::string test; std::getline(tests, test);) {
        if (test.empty() || test[0] == '#')
            continue;
        CHECK(test.ends_with(".html"));
        auto html = readFile(root + test);
        auto expected = readFile(root + test.substr(0, test.size() - 5) + "-expected.txt");
        CHECK(!html.empty() && !expected.empty());
        // A UTF-8 byte order mark is the file's encoding signature, not text: a browser's decoder drops it. loadHTML
        // takes the page as text, so the signature is dropped here.
        if (html.starts_with("\xEF\xBB\xBF"))
            html.erase(0, 3);
        std::string url = "http://layouttests.test/" + test;
        auto page = engine.createPage(test, 800, 600); CHECK(page);
        CHECK(page->loadHTML(html, url));
        page->layout();
        auto document = documentWithURL(url.c_str()); CHECK(document);
        auto want = rendererTree(expected);
        auto got = rendererTree(renderTreeAsText(*document));
        ++compared;
        if (want == got)
            continue;
        ++failed;
        size_t line = 0;
        while (line < want.size() && line < got.size() && want[line] == got[line])
            ++line;
        std::fprintf(stderr, "render tree differs: %s, line %zu of %zu (expected %zu)\n  expected: %s\n  actual:   %s\n", test.c_str(), line + 1, got.size(), want.size(),
            line < want.size() ? want[line].c_str() : "(end)", line < got.size() ? got[line].c_str() : "(end)");
    }
    std::printf("render tree dumps: %u of %u pages match WebKit's renderer tree\n", compared - failed, compared);
    CHECK(compared >= 93 && !failed);
}

// The renderers of a document as a tree of names: renderer name and flags, and the node's name. Unlike a render tree
// dump it reads no geometry, so it can be taken before any layout.
static void appendRendererOutline(const RenderObject& renderer, unsigned depth, std::string& out)
{
    out.append(depth * 2, ' ');
    out += renderer.renderName().characters();
    if (auto* node = renderer.node()) {
        out += " {";
        out += node->nodeName().utf8().data();
        out += '}';
    }
    out += '\n';
    for (auto* child = renderer.firstChildSlow(); child; child = child->nextSibling())
        appendRendererOutline(*child, depth + 1, out);
}

static std::string rendererOutline(Document& document)
{
    auto* view = renderViewOf(document); CHECK(view);
    std::string out;
    appendRendererOutline(*view, 0, out);
    return out;
}

// Each element's renderer points back at the element and carries the element's computed style; each anonymous
// renderer has no element of its own.
static void checkRendererStyles(Document& document)
{
    for (RenderObject* renderer = renderViewOf(document); renderer; renderer = renderer->nextInPreOrder()) {
        auto* element = dynamicDowncast<Element>(renderer->node());
        if (renderer->isAnonymous() || !element)
            continue;
        if (element->renderer() != renderer)
            continue; // A continuation: the element's renderer is the first part.
        CHECK(element->existingComputedStyle() == &renderer->style());
    }
}

// Tree mutation needs no layout. A page is edited through the DOM (a block inserted into an inline, an element hidden,
// one removed, a list item added, an inline made a block), and the style update alone rebuilds the render tree: the
// layout has not run when the tree is read (the view still needs layout). The tree equals the one of a fresh page
// with the final markup, before and after layout, and so does the render tree dump with its geometry.
static void checkTreeMutationWithoutLayout(Margen::Engine& engine)
{
    const char* editedURL = "http://app.test/rendertree-edited";
    const char* freshURL = "http://app.test/rendertree-fresh";
    auto edited = engine.createPage("rendertree-edited", 800, 600); CHECK(edited);
    CHECK(edited->loadHTML(
        "<!doctype html><body>"
        "<div id=text><span id=inline>one <b id=hidden>two</b> three</span></div>"
        "<ul id=list><li>first</li></ul>"
        "<div id=removed>gone</div>"
        "<p><span id=block>block</span></p>"
        "<table><tr><td>cell</td></tr></table>"
        "</body>", editedURL));
    edited->layout();
    auto document = documentWithURL(editedURL); CHECK(document);
    auto element = [&](const char* id) {
        RefPtr<Element> result = document->getElementById(WTF::String::fromUTF8(id));
        CHECK(result);
        return result;
    };
    auto* view = renderViewOf(*document); CHECK(view && !view->needsLayout());

    CHECK(!element("inline")->setInnerHTML("one <b id=hidden>two</b><div>split</div> three"_s).hasException());
    element("hidden")->setAttribute(HTMLNames::styleAttr, AtomString("display:none"_s));
    CHECK(!element("list")->setInnerHTML("<li>first</li><li>second</li>"_s).hasException());
    CHECK(!element("removed")->remove().hasException());
    element("block")->setAttribute(HTMLNames::styleAttr, AtomString("display:block"_s));
    (void)document->updateStyleIfNeeded();
    CHECK(view->needsLayout()); // The tree below was built by the style update; no layout ran since the edits.
    checkRendererStyles(*document);
    auto* split = element("inline")->renderer(); CHECK(split && split->isRenderInline());
    CHECK(!element("hidden")->renderer());
    auto* block = element("block")->renderer(); CHECK(block && block->isRenderBlockFlow() && !block->isAnonymous());
    auto* list = element("list")->renderer(); CHECK(list && list->firstChild() && list->firstChild()->nextSibling());
    auto editedOutline = rendererOutline(*document);

    auto fresh = engine.createPage("rendertree-fresh", 800, 600); CHECK(fresh);
    CHECK(fresh->loadHTML(
        "<!doctype html><body>"
        "<div id=text><span id=inline>one <b id=hidden style=\"display:none\">two</b><div>split</div> three</span></div>"
        "<ul id=list><li>first</li><li>second</li></ul>"
        "<p><span id=block style=\"display:block\">block</span></p>"
        "<table><tr><td>cell</td></tr></table>"
        "</body>", freshURL));
    fresh->layout();
    auto freshDocument = documentWithURL(freshURL); CHECK(freshDocument);
    checkRendererStyles(*freshDocument);
    auto freshOutline = rendererOutline(*freshDocument);
    if (editedOutline != freshOutline)
        std::fprintf(stderr, "edited tree:\n%s\nfresh tree:\n%s\n", editedOutline.c_str(), freshOutline.c_str());
    CHECK(editedOutline == freshOutline);

    edited->layout();
    CHECK(!view->needsLayout());
    CHECK(rendererOutline(*document) == freshOutline);
    auto editedDump = renderTreeAsText(*document);
    auto freshDump = renderTreeAsText(*freshDocument);
    if (editedDump != freshDump)
        std::fprintf(stderr, "edited dump:\n%s\nfresh dump:\n%s\n", editedDump.c_str(), freshDump.c_str());
    CHECK(editedDump == freshDump);
    std::puts("render tree mutation: the style update rebuilds the tree with no layout, and it equals a fresh page's");
}

int main()
{
    registerIntegratedRenderStageInstaller(installProbe);
    auto engine = Margen::Engine::create(); CHECK(engine);
    auto page = engine->createPage("g5-plumbing", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0}p{width:128px}</style><p>Typed stage services</p>", "http://app.test/g5"));
    page->layout();
    RefPtr<Document> document;
    Page::forEachPage([&](Page& p) {
        auto* frame = p.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8("http://app.test/g5")) document = frame->document();
    });
    CHECK(document); auto* renderer = renderViewOf(*document); CHECK(renderer);
    checkLayoutCoreInputs(*document, *renderer);
    RefPtr automatic = renderStageServices(*document); CHECK(automatic);
    CHECK(renderStageServices(*renderer) == automatic.get());
    CHECK(automatic->require(RenderStageKind::Layout) == RenderStageStatus::Ok);
    auto automaticFamily = automatic->family<ProbeFamily>(); CHECK(automaticFamily);
    CHECK(automaticFamily->visit(*renderer) == 1);
    // Ordinary descendants share the context, without a manually supplied scope.
    CHECK(renderer->firstChild()); CHECK(renderStageServices(*renderer->firstChild()) == automatic.get());
    {
        auto* child = renderer->firstChild(); CHECK(child); CHECK(child->parent());
        RenderTreeBuilder builder(*renderer);
        builder.destroy(*child);
        CHECK(!renderStageServices(*child)); // Alive in the deferred list, already detached.
        CHECK(renderStageServices(*renderer) == automatic.get());
    }
    page->layout();

    auto bare = RenderStageServices::create();
    CHECK(bare->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
    CHECK(bare->require(RenderStageKind::Paint) == RenderStageStatus::MissingPaint);
    CHECK(bare->require(RenderStageKind::Compositing) == RenderStageStatus::MissingCompositing);
    CHECK(bare->require(RenderStageKind::Invalidation) == RenderStageStatus::MissingInvalidation);
    CHECK(bare->require(RenderStageKind::ControlMetrics) == RenderStageStatus::MissingControlMetrics);
    CHECK(!bare->family<ProbeFamily>());
    // A disconnected document exercises the explicit native/scoped path.
    auto scopeDocument = Document::create(*document);
    auto integrated = createIntegratedRenderStageServices(scopeDocument);
    CHECK(integrated->require(RenderStageKind::Layout) == RenderStageStatus::Ok);
    CHECK(integrated->require(RenderStageKind::Paint) == RenderStageStatus::Ok);
    CHECK(integrated->require(RenderStageKind::Compositing) == RenderStageStatus::MissingCompositing);
    CHECK(integrated->installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Busy);
    auto cached = integrated->family<ProbeFamily>(); CHECK(cached);
    CHECK(bare->installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Ok);
    auto other = bare->family<ProbeFamily>(); CHECK(other);
    CHECK(cached->visit(*renderer) == 1); CHECK(cached->visit(*renderer) == 2);
    CHECK(other->visit(*renderer) == 1);
    // Temporarily lend this live renderer to the explicit scope, then restore it.
    automatic->detachRenderer(*renderer);
    {
        auto late = RenderStageServices::create();
        auto handle = late->family<ProbeFamily>(); CHECK(!handle);
        RenderStageRendererBinding binding(late, *renderer);
        CHECK(renderStageServices(*renderer) == late.ptr());
        CHECK(late->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
        CHECK(late->installFamily<ProbeFamily>(adoptRef(*new Probe), RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(!handle); // An installed table alone is not a layout capability.
        unsigned runs = 0;
        CHECK(late->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Ok);
        CHECK(handle); CHECK(handle->visit(*renderer) == 1); // Formerly absent cached slot now works.
        std::vector<unsigned> detachEvents;
        auto attachment = adoptRef(*new ProbeAttachment(detachEvents, false));
        WeakPtr<LayoutAttachment> weakLayout = attachment.get();
        CHECK(late->attachLayout(*renderer, std::move(attachment)) == RenderStageStatus::Ok);
        {
            RenderStageExecutionScope execution(late, RenderStageKind::Layout);
            CHECK(execution.status() == RenderStageStatus::Ok);
            late->layout()->layout(*renderer);
            CHECK(late->detachService(RenderStageKind::Layout) == RenderStageStatus::Busy);
        }
        CHECK(runs == 1);
        // First use of layout does not seal a different capability.
        CHECK(late->installPaint(adoptRef(*new ProbePaint)) == RenderStageStatus::Ok);
        CHECK(late->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(!handle); CHECK(!weakLayout);
        CHECK(detachEvents == std::vector<unsigned>({1, 2}));
        CHECK(late->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
        CHECK(renderStageServices(*renderer) == late.ptr()); // Tree remains inspectable.
        CHECK(late->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Busy);
        CHECK(late->installFamily<ProbeFamily>(adoptRef(*new Probe), RenderStageKind::Layout) == RenderStageStatus::Busy);
        auto unused = RenderStageServices::create();
        CHECK(unused->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Ok);
        CHECK(unused->require(RenderStageKind::Layout) == RenderStageStatus::Ok); // Inspection is not use.
        CHECK(unused->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(unused->installLayout(adoptRef(*new ProbeLayout(runs))) == RenderStageStatus::Ok);
    }
    std::vector<unsigned> events;
    WeakPtr<LayoutAttachment> weakAttachment;
    {
        RenderTreeStageScope tree(scopeDocument, integrated.copyRef());
        CHECK(renderStageServices(scopeDocument) == integrated.ptr());
        RenderStageRendererBinding binding(integrated, *renderer);
        CHECK(renderStageServices(*renderer) == integrated.ptr());
        CHECK(integrated->installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Busy);
        auto attachment = adoptRef(*new ProbeAttachment(events)); weakAttachment = attachment.get();
        CHECK(integrated->attachLayout(*renderer, std::move(attachment)) == RenderStageStatus::Ok);
        CHECK(integrated->layoutAttachment(*renderer)->publishedGeometryVersion() == 7);
        CHECK(!integrated->layoutAttachment(*renderer)->needsLayout());
        {
            RenderStageExecutionScope execution(integrated, RenderStageKind::Layout);
            CHECK(execution.status() == RenderStageStatus::Ok);
            RenderStageExecutionScope nested(integrated, RenderStageKind::Layout);
            CHECK(nested.status() == RenderStageStatus::Busy);
            integrated->layout()->layout(*renderer); // actual legacy virtual path
        }
        CHECK(!integrated->isExecuting());
    }
    CHECK(events == std::vector<unsigned>({1, 2})); CHECK(!weakAttachment);
    CHECK(!renderStageServices(scopeDocument)); CHECK(!renderStageServices(*renderer));
    CHECK(!cached); CHECK(other); // cached upper family is unusable after teardown
    CHECK(integrated->require(RenderStageKind::Layout) == RenderStageStatus::Detached);
    integrated->shutdown(); CHECK(events.size() == 2);
    // Rebinding uses the same identity only after all old lookups are removed.
    { RenderTreeStageScope tree(scopeDocument, bare.copyRef()); RenderStageRendererBinding binding(bare, *renderer); CHECK(renderStageServices(*renderer) == bare.ptr()); }
    CHECK(!other);
    {
        // A family with a lifecycle hook still hears about detach when the base
        // client of its kind was never installed (A1's teardown relies on this).
        auto lifecycleServices = RenderStageServices::create();
        auto lifecycle = adoptRef(*new LifecycleFamily);
        CHECK(lifecycleServices->installFamily<LifecycleFamily>(lifecycle.copyRef(), RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(lifecycleServices->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
        { RenderStageRendererBinding binding(lifecycleServices, *renderer); CHECK(lifecycle->detaches == 0); }
        CHECK(lifecycle->detaches == 1);
    }
    CHECK(automatic->attachRenderer(*renderer) == RenderStageStatus::Ok);
    WeakPtr<RenderStageServices> weak;
    { auto context = RenderStageServices::create(); weak = context.get(); CHECK(weak); }
    CHECK(!weak);
    page->layout();
    // Normal page navigation destroys the old renderers, including the view.
    CHECK(page->loadHTML("<p>Replacement tree</p>", "http://app.test/replacement"));
    page->layout();
    CHECK(!automatic->isActive()); CHECK(!automaticFamily);
    CHECK(!renderStageServices(*document));
    checkLayoutAttachmentTeardown(*engine);
    checkRenderElementStages(*engine);
    checkFrameViewStages(*engine);
    checkRenderBoxStages(*engine);
    checkRenderBoxModelStages(*engine);
    checkTreeOnlyTextAttachment(*engine);
    checkRendererFamilyStages(*engine);
    checkLineLayoutStages(*engine);
    checkRenderTreeDumps(*engine);
    checkTreeMutationWithoutLayout(*engine);
    std::puts("G5 plumbing GREEN: typed dispatch, per-tree state, missing capabilities, reentrancy, attachment ordering, weak lifetime, automatic integrated creation/teardown, integrated layout, layout attachment teardown orders, RenderElement stage families, frame-view stage families, RenderBox stage families, tree-only text attachment, grid, layer, block, block-flow, flex, table and control stage families, line layout stage family, render tree dumps of LayoutTests pages, tree mutation without layout");
}
