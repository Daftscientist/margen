// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "margen/margen.h"
#include <WebCore/Document.h>
#include <WebCore/LayoutAttachment.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/Page.h>
#include <WebCore/RenderLayoutClient.h>
#include <WebCore/RenderStageServices.h>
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
    explicit ProbeAttachment(std::vector<unsigned>& events) : m_events(events) { }
    ~ProbeAttachment() { m_events.push_back(2); }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetach(RenderObject& renderer) final { CHECK(!renderStageServices(renderer)); m_events.push_back(1); }
    uint64_t publishedGeometryVersion() const final { return 7; }
    bool needsLayout() const final { return false; }
private:
    std::vector<unsigned>& m_events;
};
int main()
{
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
    CHECK(!renderStageServices(*document)); CHECK(!renderStageServices(*renderer));
    auto bare = RenderStageServices::create();
    CHECK(bare->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
    CHECK(bare->require(RenderStageKind::Paint) == RenderStageStatus::MissingPaint);
    CHECK(bare->require(RenderStageKind::Compositing) == RenderStageStatus::MissingCompositing);
    CHECK(bare->require(RenderStageKind::Invalidation) == RenderStageStatus::MissingInvalidation);
    CHECK(bare->require(RenderStageKind::ControlMetrics) == RenderStageStatus::MissingControlMetrics);
    CHECK(!bare->family<ProbeFamily>());
    auto integrated = createIntegratedRenderStageServices(*document);
    CHECK(integrated->require(RenderStageKind::Layout) == RenderStageStatus::Ok);
    CHECK(integrated->require(RenderStageKind::Paint) == RenderStageStatus::Ok);
    CHECK(integrated->require(RenderStageKind::Compositing) == RenderStageStatus::MissingCompositing);
    CHECK(integrated->installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Ok);
    CHECK(integrated->installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Busy);
    auto cached = integrated->family<ProbeFamily>(); CHECK(cached);
    CHECK(bare->installFamily<ProbeFamily>(adoptRef(*new Probe)) == RenderStageStatus::Ok);
    auto other = bare->family<ProbeFamily>(); CHECK(other);
    CHECK(cached->visit(*renderer) == 1); CHECK(cached->visit(*renderer) == 2);
    CHECK(other->visit(*renderer) == 1);
    std::vector<unsigned> events;
    WeakPtr<LayoutAttachment> weakAttachment;
    {
        RenderTreeStageScope tree(*document, integrated.copyRef());
        CHECK(renderStageServices(*document) == integrated.ptr());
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
    CHECK(!renderStageServices(*document)); CHECK(!renderStageServices(*renderer));
    CHECK(!cached); CHECK(other); // cached upper family is unusable after teardown
    CHECK(integrated->require(RenderStageKind::Layout) == RenderStageStatus::Detached);
    integrated->shutdown(); CHECK(events.size() == 2);
    // Rebinding uses the same identity only after all old lookups are removed.
    { RenderTreeStageScope tree(*document, bare.copyRef()); RenderStageRendererBinding binding(bare, *renderer); CHECK(renderStageServices(*renderer) == bare.ptr()); }
    CHECK(!other);
    WeakPtr<RenderStageServices> weak;
    { auto context = RenderStageServices::create(); weak = context.get(); CHECK(weak); }
    CHECK(!weak);
    page->layout();
    std::puts("G5 plumbing GREEN: typed dispatch, per-tree state, missing capabilities, reentrancy, attachment ordering, weak lifetime, integrated layout");
}
