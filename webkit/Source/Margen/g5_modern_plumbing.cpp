// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// G5 modern: the layout family of LayoutIntegration::LineLayout, the lines of a block (part of
// margen_g5_plumbing). Tree code asks eight things of a block's lines that only layout can answer; they are
// forwarders in the tree half and reach their bodies through LineLayoutLayoutClient.
//
//  1. Integrated: the family is installed in a document's services context, a block gets its lines, the
//     forwarders give the answers of the real bodies, and a tree edit goes through them.
//  2. Without layout: in a context that never had a layout service every forwarder answers "none" and runs
//     no layout code.
//  3. With a fake family: each forwarder calls the family with the lines and the operands and returns the
//     family's answer; the real bodies do not run. Once the layout service is detached the forwarders stop.
#include "config.h"
#include "margen/margen.h"
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/HTMLNames.h>
#include <WebCore/LayoutIntegrationLineLayout.h>
#include <WebCore/LineLayoutStageClients.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/Page.h>
#include <WebCore/RenderBlockFlow.h>
#include "RenderBlockFlowInlines.h"
#include <WebCore/RenderInline.h>
#include <WebCore/RenderLayoutClient.h>
#include "RenderObjectInlines.h"
#include <WebCore/RenderStageServices.h>
#include <wtf/RefCounted.h>
#include <cstdio>
#include <cstdlib>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "G5 modern FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)
using namespace WebCore;
using LayoutIntegration::LineLayout;

namespace {

// The base layout service of the fake context: it makes the layout capability present, and nothing in
// these checks may reach it (the operations under test go to the line layout family only).
class LayoutCapability final : public RenderLayoutClient, public RefCounted<LayoutCapability> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void layout(RenderElement&) final { CHECK(false); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox&) const final { CHECK(false); return { }; }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject&) final { }
};

// What the fake family was asked, and with which operands.
struct LineLog {
    unsigned contains { 0 }; unsigned rects { 0 }; unsigned styleUpdates { 0 }; unsigned rootStyleChanges { 0 }; unsigned styleChanges { 0 };
    unsigned mutationQuestions { 0 }; unsigned insertions { 0 }; unsigned removals { 0 }; unsigned detaches { 0 };
    const LineLayout* lines { nullptr }; const RenderObject* renderer { nullptr }; const RenderElement* parent { nullptr };
    bool isRemoval { false };
};

// Every answer is the opposite of what a context without layout answers, so the two cannot be confused.
class FakeLineLayoutLayout final : public LineLayoutLayoutClient, public RefCounted<FakeLineLayoutLayout> {
public:
    explicit FakeLineLayoutLayout(LineLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.detaches; }
    bool contains(const LineLayout& lines, const RenderElement& renderer) final { ++m_log.contains; m_log.lines = &lines; m_log.renderer = &renderer; return true; }
    LayoutRect enclosingBorderBoxRectFor(const LineLayout& lines, const RenderInline& renderer) final { ++m_log.rects; m_log.lines = &lines; m_log.renderer = &renderer; return { 1, 2, 3, 4 }; }
    void updateStyle(const RenderObject& renderer) final { ++m_log.styleUpdates; m_log.renderer = &renderer; }
    bool rootStyleWillChange(LineLayout& lines, const RenderBlockFlow& root, const Style::ComputedStyle&) final { ++m_log.rootStyleChanges; m_log.lines = &lines; m_log.renderer = &root; return true; }
    bool styleWillChange(LineLayout& lines, const RenderElement& renderer, const Style::ComputedStyle&, Style::Difference) final { ++m_log.styleChanges; m_log.lines = &lines; m_log.renderer = &renderer; return true; }
    bool shouldInvalidateLineLayoutAfterTreeMutation(const RenderBlockFlow& parent, const RenderObject& renderer, const LineLayout& lines, bool isRemoval) final
    {
        ++m_log.mutationQuestions; m_log.lines = &lines; m_log.parent = &parent; m_log.renderer = &renderer; m_log.isRemoval = isRemoval;
        return false;
    }
    bool insertedIntoTree(LineLayout& lines, const RenderElement& parent, RenderObject& child) final { ++m_log.insertions; m_log.lines = &lines; m_log.parent = &parent; m_log.renderer = &child; return true; }
    bool removedFromTree(LineLayout& lines, const RenderElement& parent, RenderObject& child) final { ++m_log.removals; m_log.lines = &lines; m_log.parent = &parent; m_log.renderer = &child; return true; }
private:
    LineLog& m_log;
};

// Runs the body in a forked child and reports whether it stopped with a crash signal (the explicit
// assertions). A timeout (SIGALRM) or a normal exit is not a crash.
template<typename Body> bool crashesWhen(Body&& body)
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

RefPtr<Document> documentWithURL(const char* url)
{
    RefPtr<Document> found;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            found = frame->document();
    });
    return found;
}

template<typename Renderer> Renderer* rendererOf(Document& document, const char* id)
{
    auto element = document.getElementById(WTF::String::fromUTF8(id)); CHECK(element);
    auto* renderer = dynamicDowncast<Renderer>(element->renderer()); CHECK(renderer);
    return renderer;
}

} // namespace

void checkLineLayoutStages(Margen::Engine&);
void checkLineLayoutStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-modern";
    auto page = engine.createPage("g5-modern", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0;font-size:10px}</style>"
        "<div id=f style='width:200px'><span id=s>one</span><br id=br>two</div>", url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);
    auto* services = renderStageServices(*document); CHECK(services);

    // 1. Integrated: the family is installed; the block has two lines and the span a box on the first.
    CHECK(services->family<LineLayoutLayoutClient>());
    auto* flow = rendererOf<RenderBlockFlow>(*document, "f");
    auto* span = rendererOf<RenderInline>(*document, "s");
    {
        auto* lines = flow->inlineLayout(); CHECK(lines);
        CHECK(lines->lineCount() == 2 && lines->hasContentfulInlineLine());
        CHECK(LineLayout::containing(*span) == lines);
        CHECK(lines->contains(*span));
        CHECK(!lines->contains(*flow)); // A block is not a box on its own lines.
        auto spanRect = lines->enclosingBorderBoxRectFor(*span);
        CHECK(spanRect.x() == 0 && spanRect.y() == 0 && spanRect.width() > 0 && spanRect.height() > 0);
    }
    // Removing the line break goes through the tree-edit forwarders; the next layout leaves one line.
    document->getElementById(WTF::String::fromUTF8("br"))->setAttribute(HTMLNames::styleAttr, AtomString("display:none"_s));
    page->layout();
    CHECK(flow->inlineLayout() && flow->inlineLayout()->lineCount() == 1);
    CHECK(flow->inlineLayout()->contains(*span));

    // Leaving the integrated context releases the block's lines (the layout service is told and drops them).
    services->detachRenderer(*flow);
    CHECK(!flow->inlineLayout() && !renderStageServices(*flow));
    // A block bound to no context has no layout box whose style could be stale.
    LineLayout::updateStyle(*flow);

    // 2. A context that never had a layout service. No layout would ever build lines there, so the lines are
    // built here by hand; every forwarder answers "none" and no layout code runs.
    {
        auto treeOnly = RenderStageServices::create();
        RenderStageRendererBinding binding(treeOnly, *flow);
        CHECK(treeOnly->require(RenderStageKind::Layout) == RenderStageStatus::MissingLayout);
        auto lines = makeUnique<LineLayout>(*flow);
        CHECK(!lines->contains(*span));
        CHECK(lines->enclosingBorderBoxRectFor(*span).isEmpty());
        LineLayout::updateStyle(*flow);
        CHECK(!lines->rootStyleWillChange(*flow, flow->style()));
        CHECK(!lines->styleWillChange(*span, span->style(), Style::DifferenceResult::Layout));
        CHECK(LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(*flow, *span, *lines, false));
        CHECK(LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(*flow, *span, *lines, true));
        CHECK(!lines->insertedIntoTree(*flow, *span));
        CHECK(!lines->removedFromTree(*flow, *span));
        CHECK(!lines->isDamaged()); // No layout code ran.
    }

    // 3. A fake family: the forwarders call it with the lines and the operands and return its answers.
    {
        LineLog log;
        auto fake = RenderStageServices::create();
        CHECK(fake->installLayout(adoptRef(*new LayoutCapability)) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<LineLayoutLayoutClient>(adoptRef(*new FakeLineLayoutLayout(log)), RenderStageKind::Layout) == RenderStageStatus::Ok);
        {
            RenderStageRendererBinding binding(fake, *flow);
            // Built by hand, as the layout service of this context would build them. They are taken down
            // before the binding ends, as a layout service takes its lines down before it lets a block go.
            auto ownLines = makeUnique<LineLayout>(*flow);
            auto* lines = ownLines.get();
            CHECK(lines->contains(*flow)); // The real body says no (step 1).
            CHECK(log.contains == 1 && log.lines == lines && log.renderer == flow);
            CHECK(lines->enclosingBorderBoxRectFor(*span) == LayoutRect(1, 2, 3, 4));
            CHECK(log.rects == 1 && log.lines == lines && log.renderer == span);
            LineLayout::updateStyle(*flow);
            CHECK(log.styleUpdates == 1 && log.renderer == flow);
            CHECK(lines->rootStyleWillChange(*flow, flow->style()));
            CHECK(log.rootStyleChanges == 1 && log.lines == lines && log.renderer == flow);
            CHECK(lines->styleWillChange(*span, span->style(), Style::DifferenceResult::Layout));
            CHECK(log.styleChanges == 1 && log.lines == lines && log.renderer == span);
            CHECK(!LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(*flow, *span, *lines, true));
            CHECK(log.mutationQuestions == 1 && log.lines == lines && log.parent == flow && log.renderer == span && log.isRemoval);
            CHECK(lines->insertedIntoTree(*flow, *span));
            CHECK(log.insertions == 1 && log.lines == lines && log.parent == flow && log.renderer == span);
            CHECK(lines->removedFromTree(*flow, *span));
            CHECK(log.removals == 1 && log.lines == lines && log.parent == flow && log.renderer == span);
            CHECK(!lines->isDamaged()); // The real bodies did not run.

            // Detaching the layout service while lines remain is a lifetime violation: nothing can read or
            // update them any more, so a request stops instead of answering. Each case runs in a child
            // process, which detaches the service there; detaching alone does not stop.
            CHECK(!crashesWhen([&] { CHECK(fake->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok); }));
            CHECK(crashesWhen([&] { (void)fake->detachService(RenderStageKind::Layout); (void)lines->contains(*span); }));
            CHECK(crashesWhen([&] { (void)fake->detachService(RenderStageKind::Layout); (void)lines->removedFromTree(*flow, *span); }));
            CHECK(crashesWhen([&] { (void)fake->detachService(RenderStageKind::Layout); LineLayout::updateStyle(*flow); }));
            CHECK(crashesWhen([&] { (void)fake->detachService(RenderStageKind::Layout); (void)LineLayout::shouldInvalidateLineLayoutAfterTreeMutation(*flow, *span, *lines, true); }));
            CHECK(log.contains == 1 && log.styleUpdates == 1 && log.removals == 1 && log.mutationQuestions == 1 && !log.detaches);
        }
        CHECK(log.detaches == 1); // Once per renderer.
    }

    // Back in the integrated context the block is laid out again and has its line.
    CHECK(services->attachRenderer(*flow) == RenderStageStatus::Ok);
    flow->setNeedsLayout();
    page->layout();
    CHECK(flow->inlineLayout() && flow->inlineLayout()->lineCount() == 1 && flow->inlineLayout()->contains(*span));

    document = nullptr;
    page = nullptr;
    std::puts("G5 modern GREEN: the line layout family is installed in the integrated engine, its forwarders give the answers of the layout bodies, a tree edit goes through them, they answer none without a layout service, dispatch to a fake family with the lines and operands, and stop after layout was detached");
}
