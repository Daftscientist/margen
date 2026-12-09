// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "margen/margen.h"
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/HTMLNames.h>
#include "../WebCore/rendering/updating/RenderTreeBuilder.h"
#include <WebCore/FrameViewStageClients.h>
#include <WebCore/LayoutAttachment.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameViewBase.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/Page.h>
#include <WebCore/RenderLayoutClient.h>
#include "../WebCore/rendering/stage/a1/RenderObjectStageClients.h"
#include "LayoutBox.h"
#include "LayoutBoxGeometry.h"
#include "LayoutInitialContainingBlock.h"
#include "LayoutState.h"
#include "LayoutElementBox.h"
#include <WebCore/RenderPaintClient.h>
#include <WebCore/RenderStageServices.h>
#include <WebCore/RenderBox.h>
#include <WebCore/RenderView.h>
#include <wtf/RefCounted.h>
#include <cstdio>
#include <cstdlib>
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
    for (RenderObject* r = document.renderView(); r; r = r->nextInPreOrder()) {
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
    for (RenderObject* r = document.renderView(); r; r = r->nextInPreOrder()) {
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
        auto* view = document->renderView(); CHECK(view);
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
    auto* view = document->renderView(); CHECK(view);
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
    CHECK(document); auto* renderer = document->renderView(); CHECK(renderer);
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
    checkFrameViewStages(*engine);
    std::puts("G5 plumbing GREEN: typed dispatch, per-tree state, missing capabilities, reentrancy, attachment ordering, weak lifetime, automatic integrated creation/teardown, integrated layout, layout attachment teardown orders, frame-view stage families");
}
