// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// G5 G, H, B3, B4, F, T and C: the renderer families of RenderGrid, RenderLayer, RenderBlock, RenderBlockFlow, the
// flex boxes, the table renderers and the form controls, run in the integrated engine (part of margen_g5_plumbing;
// docs/STUBS.md asked for these checks once the engine build runs).
//
//  1. Integrated: every family is installed in a document's services context (the integrated engine has no
//     compositing service), and a page that needs each family's moved bodies lays out and paints with the right
//     geometry and pixels. The forwarders reach the bodies only through the families,
//     so the right answer means the integrated families ran them.
//  2. RenderGrid, with fake families: each forwarder calls its family with the renderer and operands and returns
//     the family's answer; a grid baseline in a context that never had layout is "no baseline", and in one whose
//     layout was detached the request stops, as RenderGrid.cpp documents.
//  3. Changes after layout: a grid lanes, flex or grid container that changes after it was laid out gets the layout it would
//     have had from the start.
#include "config.h"
#include "margen/margen.h"
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/FrameDestructionObserverInlines.h>
#include <WebCore/HTMLNames.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/Page.h>
#include <WebCore/RenderBlockFlow.h>
#include <WebCore/RenderBlockFlowStageClients.h>
#include <WebCore/RenderBlockStageClients.h>
#include <WebCore/RenderDeprecatedFlexibleBoxStageClients.h>
#include <WebCore/RenderFlexibleBoxStageClients.h>
#include <WebCore/RenderTableStageClients.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/TextControlStageClients.h>
#include "RenderGrid.h"
#include <WebCore/RenderGridStageClients.h>
#include <WebCore/RenderLayer.h>
#include <WebCore/RenderLayerStageClients.h>
#include <WebCore/RenderLayoutClient.h>
#include <WebCore/RenderObjectNode.h>
#include <WebCore/RenderPaintClient.h>
#include <WebCore/RenderStageServices.h>
#include <WebCore/RenderTreeAsText.h>
#include <WebCore/StyleComputedStyle+GettersInlines.h>
#include <wtf/RefCounted.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "G5 families FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)
using namespace WebCore;

namespace {

// The base layout and paint services of a fake context: they make the capabilities present, and nothing in these
// checks may reach them (the grid operations under test go to the grid families only).
class LayoutCapability final : public RenderLayoutClient, public RefCounted<LayoutCapability> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void layout(RenderElement&) final { CHECK(false); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox&) const final { CHECK(false); return { }; }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject&) final { }
};
class PaintCapability final : public RenderPaintClient, public RefCounted<PaintCapability> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void paint(RenderElement&, PaintInfo&, const LayoutPoint&) final { CHECK(false); }
    void willDetachRenderer(RenderObject&) final { }
};

struct GridLog {
    unsigned layouts { 0 }; unsigned stretches { 0 }; unsigned baselines { 0 }; unsigned layoutDetaches { 0 }; unsigned paintDetaches { 0 };
    const RenderGrid* renderer { nullptr }; const RenderBox* item { nullptr };
    LayoutUnit pageLogicalHeight;
};
class FakeGridLayout final : public RenderGridLayoutClient, public RefCounted<FakeGridLayout> {
public:
    explicit FakeGridLayout(GridLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.layoutDetaches; }
    void layoutBlock(RenderGrid& renderer, RelayoutChildren, LayoutUnit pageLogicalHeight) final { ++m_log.layouts; m_log.renderer = &renderer; m_log.pageLogicalHeight = pageLogicalHeight; }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderGrid&) final { CHECK(false); return { }; }
    void layoutOutOfFlowBox(RenderGrid&, RenderBox&, RelayoutChildren, bool) final { CHECK(false); }
    bool willStretchItem(const RenderGrid& renderer, const RenderBox& item, LogicalBoxAxis, StretchingMode) final { ++m_log.stretches; m_log.renderer = &renderer; m_log.item = &item; return true; }
    LayoutRange gridAreaRangeForOutOfFlow(const RenderGrid&, const RenderBox&, Style::GridTrackSizingDirection) final { CHECK(false); return { }; }
    bool isChildEligibleForMarginTrim(const RenderGrid&, Style::MarginTrimSide, const RenderBox&) final { CHECK(false); return false; }
    bool isPlacedInStackingAxis(const RenderGrid&, const RenderBox&) final { CHECK(false); return false; }
    std::optional<LayoutUnit> firstLineBaseline(const RenderGrid& renderer) final { ++m_log.baselines; m_log.renderer = &renderer; return LayoutUnit(4321); }
    std::optional<LayoutUnit> lastLineBaseline(const RenderGrid& renderer) final { ++m_log.baselines; m_log.renderer = &renderer; return LayoutUnit(8765); }
private:
    GridLog& m_log;
};
class FakeGridPaint final : public RenderGridPaintClient, public RefCounted<FakeGridPaint> {
public:
    explicit FakeGridPaint(GridLog& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.paintDetaches; }
    void paintChildren(RenderGrid&, PaintInfo&, const LayoutPoint&, PaintInfo&, bool) final { CHECK(false); }
private:
    GridLog& m_log;
};

// Runs the body in a forked child and reports whether it stopped with a crash signal (the explicit capability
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

// The RGBA of the pixel at (x, y).
std::array<int, 4> pixel(const Margen::Bitmap& bitmap, int x, int y)
{
    CHECK(x >= 0 && y >= 0 && x < bitmap.width && y < bitmap.height);
    auto* p = &bitmap.rgba[(static_cast<size_t>(y) * bitmap.width + x) * 4];
    return { p[0], p[1], p[2], p[3] };
}
bool near(int value, int expected) { return std::abs(value - expected) <= 2; }

void setStyle(Document& document, const char* id, const char* style)
{
    RefPtr element = document.getElementById(WTF::String::fromUTF8(id)); CHECK(element);
    element->setAttribute(HTMLNames::styleAttr, AtomString(WTF::String::fromUTF8(style)));
}

// A page with one container (id g, 300px wide, grid lanes unless its style says otherwise), a change of it, and the page that has
// the change from the start.
struct LayoutChange {
    const char* what;
    const char* before;
    void (*change)(Document&);
    const char* after;
};

constexpr LayoutChange layoutChanges[] = {
    { "an item comes before the others",
        "<div id=g style='grid-template-columns:1fr 1fr 1fr;grid-lanes-pack:dense'><div></div><div style='grid-column:span 2'></div></div>",
        [](Document& document) { CHECK(!document.getElementById(WTF::String::fromUTF8("g"))->insertAdjacentHTML("afterbegin"_s, "<div style='height:40px'></div>"_s).hasException()); },
        "<div id=g style='grid-template-columns:1fr 1fr 1fr;grid-lanes-pack:dense'><div style='height:40px'></div><div></div><div style='grid-column:span 2'></div></div>" },
    { "the last item goes, and the repeated tracks have none",
        "<div id=g style='grid-template-columns:repeat(auto-fit, 50px)'><div id=a></div></div>",
        [](Document& document) { CHECK(!document.getElementById(WTF::String::fromUTF8("a"))->remove().hasException()); },
        "<div id=g style='grid-template-columns:repeat(auto-fit, 50px)'></div>" },
    { "an item gets narrower, so more automatic tracks fit",
        "<div id=g style='grid-template-columns:repeat(auto-fill, auto)'><div id=a style='width:120px'></div><div style='width:10px'></div><div style='width:20px'></div></div>",
        [](Document& document) { setStyle(document, "a", "width:10px"); },
        "<div id=g style='grid-template-columns:repeat(auto-fill, auto)'><div style='width:10px'></div><div style='width:10px'></div><div style='width:20px'></div></div>" },
    { "an item of a subgrid gets narrower",
        "<div id=g style='grid-template-columns:repeat(auto-fill, auto)'><div style='display:grid;grid-template-columns:subgrid;grid-column:span 2'><div id=a style='width:120px'></div><div style='width:10px'></div></div><div style='width:20px'></div></div>",
        [](Document& document) { setStyle(document, "a", "width:10px"); },
        "<div id=g style='grid-template-columns:repeat(auto-fill, auto)'><div style='display:grid;grid-template-columns:subgrid;grid-column:span 2'><div style='width:10px'></div><div style='width:10px'></div></div><div style='width:20px'></div></div>" },
    { "the container gets wider",
        "<div id=g style='width:50px;grid-template-columns:repeat(auto-fit, minmax(30px, auto))'><div></div><div></div><div></div></div>",
        [](Document& document) { setStyle(document, "g", "grid-template-columns:repeat(auto-fit, minmax(30px, auto))"); },
        "<div id=g style='grid-template-columns:repeat(auto-fit, minmax(30px, auto))'><div></div><div></div><div></div></div>" },
    { "the lanes become rows that are filled from the end",
        "<div id=g style='grid-template-columns:50px 50px;grid-template-rows:20px 20px;height:100px'><div style='width:10px'></div><div style='width:20px'></div><div style='width:30px'></div></div>",
        [](Document& document) { setStyle(document, "g", "grid-template-columns:50px 50px;grid-template-rows:20px 20px;height:100px;grid-lanes-direction:row fill-reverse"); },
        "<div id=g style='grid-template-columns:50px 50px;grid-template-rows:20px 20px;height:100px;grid-lanes-direction:row fill-reverse'><div style='width:10px'></div><div style='width:20px'></div><div style='width:30px'></div></div>" },
    { "the container becomes a normal grid",
        "<div id=g style='grid-template-columns:1fr 1fr;height:100px'><div></div><div style='height:30px'></div><div></div></div>",
        [](Document& document) { setStyle(document, "g", "grid-template-columns:1fr 1fr;height:100px;display:grid"); },
        "<div id=g style='grid-template-columns:1fr 1fr;height:100px;display:grid'><div></div><div style='height:30px'></div><div></div></div>" },
    // The flex container is the containing block of its positioned child, and keeps its size.
    { "a centred positioned child of a flex container goes to the start",
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:center'><div style='position:absolute;width:20px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;justify-content:flex-start"); },
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:flex-start'><div style='position:absolute;width:20px'></div></div>" },
    { "a positioned child of a flex container goes from the end to the start",
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:flex-end'><div style='position:absolute;width:20px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;justify-content:flex-start"); },
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:flex-start'><div style='position:absolute;width:20px'></div></div>" },
    { "a positioned child of a flex container goes to the start of the cross axis",
        "<div id=g style='display:flex;position:relative;height:100px;align-items:center'><div style='position:absolute;width:20px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;align-items:flex-start"); },
        "<div id=g style='display:flex;position:relative;height:100px;align-items:flex-start'><div style='position:absolute;width:20px'></div></div>" },
    { "a flex row with a positioned child is no longer reversed",
        "<div id=g style='display:flex;position:relative;height:100px;flex-direction:row-reverse'><div style='position:absolute;width:20px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;flex-direction:row"); },
        "<div id=g style='display:flex;position:relative;height:100px;flex-direction:row'><div style='position:absolute;width:20px'></div></div>" },
    { "flex lines with a positioned child no longer wrap in reverse",
        "<div id=g style='display:flex;position:relative;height:100px;flex-wrap:wrap-reverse;align-items:flex-start'><div style='position:absolute;width:20px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;flex-wrap:wrap;align-items:flex-start"); },
        "<div id=g style='display:flex;position:relative;height:100px;flex-wrap:wrap;align-items:flex-start'><div style='position:absolute;width:20px'></div></div>" },
    { "a positioned child of a flex container with an inset in the other axis goes to the start",
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:center'><div style='position:absolute;width:20px;top:5px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;justify-content:flex-start"); },
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:flex-start'><div style='position:absolute;width:20px;top:5px'></div></div>" },
    { "a positioned child of a flex container goes from the start to the centre",
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:flex-start'><div style='position:absolute;width:20px'></div></div>",
        [](Document& document) { setStyle(document, "g", "display:flex;position:relative;height:100px;justify-content:center"); },
        "<div id=g style='display:flex;position:relative;height:100px;justify-content:center'><div style='position:absolute;width:20px'></div></div>" },
    // The space above the contents of the item goes when its contents are not aligned any more.
    { "a grid item with aligned contents aligns itself",
        "<div id=g style='display:grid;position:relative;grid-template-columns:100px 100px'><div id=a style='height:auto;align-content:baseline'>a</div><div style='height:auto;padding-top:20px;align-content:baseline'>b</div></div>",
        [](Document& document) { setStyle(document, "a", "height:auto;align-content:baseline;align-self:baseline"); },
        "<div id=g style='display:grid;position:relative;grid-template-columns:100px 100px'><div id=a style='height:auto;align-content:baseline;align-self:baseline'>a</div><div style='height:auto;padding-top:20px;align-content:baseline'>b</div></div>" },
    { "a grid item with aligned contents leaves the flow",
        "<div id=g style='display:grid;position:relative;grid-template-columns:100px 100px'><div id=a style='height:auto;align-content:baseline'>a</div><div style='height:auto;padding-top:20px;align-content:baseline'>b</div></div>",
        [](Document& document) { setStyle(document, "a", "height:auto;align-content:baseline;position:absolute"); },
        "<div id=g style='display:grid;position:relative;grid-template-columns:100px 100px'><div id=a style='height:auto;align-content:baseline;position:absolute'>a</div><div style='height:auto;padding-top:20px;align-content:baseline'>b</div></div>" },
};

// Some results are kept from one layout to the next: the number of repeated tracks, the places and the baseline offsets of the
// items, and the places of positioned children. A change must work them out again: the render tree is then the one of the page that
// has the change from the start.
void checkLayoutAfterChanges(Margen::Engine& engine)
{
    auto load = [&](Margen::Page& page, const char* url, const char* container) {
        CHECK(page.loadHTML(std::string("<!doctype html><style>body{margin:0} #g{display:grid-lanes;width:300px} #g div{height:10px}</style>") + container, url));
        page.layout();
        auto document = documentWithURL(url); CHECK(document);
        return document;
    };
    unsigned failures = 0;
    for (auto& change : layoutChanges) {
        auto page = engine.createPage("layout-changed", 320, 240); CHECK(page);
        auto finalPage = engine.createPage("layout-final", 320, 240); CHECK(finalPage);
        auto document = load(*page, "http://app.test/layout-changed", change.before);
        auto finalDocument = load(*finalPage, "http://app.test/layout-final", change.after);
        auto expected = externalRepresentation(finalDocument->frame());
        CHECK(externalRepresentation(document->frame()) != expected); // Otherwise the case would check nothing.
        change.change(*document);
        page->layout();
        auto actual = externalRepresentation(document->frame());
        if (actual != expected) {
            std::fprintf(stderr, "G5 families FAIL: layout after a change (%s):\n%s\nexpected:\n%s\n", change.what, actual.utf8().data(), expected.utf8().data());
            ++failures;
        }
    }
    if (failures)
        std::exit(1);
}

} // namespace

void checkRendererFamilyStages(Margen::Engine&);
void checkRendererFamilyStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-families";
    auto page = engine.createPage("g5-families", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0;font-size:10px} div{box-sizing:border-box}"
        " #g{display:grid;grid-template-columns:30px 50px;width:80px;height:20px;align-items:start}"
        " #g1{height:10px;background:#f00} #g2{height:20px;background:#0f0}"
        " #b{position:relative;width:100px;height:40px} #ab{position:absolute;left:7px;top:9px;width:11px;height:13px;background:#00f}"
        " #f{width:100px;height:30px} #fl{float:left;width:25px;height:25px;background:#ff0}"
        " #l{position:relative;left:10px;opacity:0.5;width:40px;height:40px;background:#000}"
        " #fx{display:flex;justify-content:space-between;width:100px;height:10px} #fx1,#fx2{width:20px;height:10px} #fx2{background:#f0f}"
        " #df{display:-webkit-box;width:100px;height:10px} #df1{width:30px} #df2{-webkit-box-flex:1;background:#0ff}"
        " #tb{border-spacing:0;border-collapse:separate} #tb td{padding:0;height:10px} #c1{width:30px;background:#800000} #c2{width:40px}"
        " #pr{display:block;width:60px;height:8px} #in{display:block;width:50px}</style>"
        "<div id=g><div id=g1></div><div id=g2></div></div>"
        "<div id=b><div id=ab></div></div>"
        "<div id=f><div id=fl></div><span id=t>x</span></div>"
        "<div id=l></div>"
        "<div id=fx><div id=fx1></div><div id=fx2></div></div>"
        "<div id=df><div id=df1></div><div id=df2></div></div>"
        "<table id=tb><tr><td id=c1></td><td id=c2></td></tr></table>"
        "<progress id=pr value=0.5 max=1></progress><input id=in>", url));
    page->layout();
    auto document = documentWithURL(url); CHECK(document);
    auto* services = renderStageServices(*document); CHECK(services);

    // 1. Integrated: the families are installed, and the moved bodies give the right geometry and pixels.
    CHECK(services->family<RenderGridLayoutClient>() && services->family<RenderGridPaintClient>());
    CHECK(services->family<RenderBlockLayoutClient>() && services->family<RenderBlockPaintClient>());
    CHECK(services->family<RenderBlockFlowLayoutClient>() && services->family<RenderBlockFlowPaintClient>());
    CHECK(services->family<RenderLayerLayoutClient>() && services->family<RenderLayerPaintClient>());
    CHECK(services->family<RenderFlexibleBoxLayoutClient>() && services->family<RenderFlexibleBoxPaintClient>());
    CHECK(services->family<RenderDeprecatedFlexibleBoxLayoutClient>());
    CHECK(services->family<RenderTableLayoutClient>() && services->family<RenderTablePaintClient>());
    CHECK(services->family<NativeControlLayoutClient>() && services->family<NativeControlPaintClient>());
    CHECK(services->family<TextControlLayoutClient>());
    // The layer's compositing family is gated on paint (docs/STUBS.md, G5 H), and there is no compositing service.
    CHECK(services->family<RenderLayerCompositingClient>());
    CHECK(services->require(RenderStageKind::Compositing) == RenderStageStatus::MissingCompositing);

    auto* grid = rendererOf<RenderGrid>(*document, "g");
    auto* g1 = rendererOf<RenderBox>(*document, "g1");
    auto* g2 = rendererOf<RenderBox>(*document, "g2");
    // Grid layout (G layout family): the items sit in the 30px and 50px columns.
    CHECK(g1->x() == 0 && g1->borderBoxWidth() == 30 && g1->borderBoxHeight() == 10);
    CHECK(g2->x() == 30 && g2->borderBoxWidth() == 50 && g2->borderBoxHeight() == 20);
    CHECK(grid->borderBoxWidth() == 80 && grid->borderBoxHeight() == 20);
    // Out-of-flow layout of a block (B3 layout family): the absolute box against its relative container.
    auto* ab = rendererOf<RenderBox>(*document, "ab");
    CHECK(ab->x() == 7 && ab->y() == 9 && ab->borderBoxWidth() == 11 && ab->borderBoxHeight() == 13);
    // Block-flow layout with a float (B4 layout family): the float is at the start and the text line beside it.
    auto* flow = rendererOf<RenderBlockFlow>(*document, "f");
    auto* fl = rendererOf<RenderBox>(*document, "fl");
    CHECK(fl->x() == 0 && fl->y() == 0 && fl->borderBoxWidth() == 25);
    CHECK(flow->containsFloats());
    // A layer (H families): the relative, translucent box has a self-painting layer and is not composited.
    auto* layered = rendererOf<RenderLayerModelObject>(*document, "l");
    CHECK(layered->hasLayer() && layered->layer()->isSelfPaintingLayer());
    CHECK(!layered->layer()->isComposited());

    // Flex layout (F layout family): the second item at the end of the line; the old -webkit-box flexes its second child.
    auto* fx2 = rendererOf<RenderBox>(*document, "fx2");
    CHECK(fx2->x() == 80 && fx2->borderBoxWidth() == 20);
    auto* df2 = rendererOf<RenderBox>(*document, "df2");
    CHECK(df2->x() == 30 && df2->borderBoxWidth() == 70);
    // Table layout (T layout family): the cells take their widths, side by side.
    auto* c1 = rendererOf<RenderBox>(*document, "c1");
    auto* c2 = rendererOf<RenderBox>(*document, "c2");
    CHECK(c1->x() == 0 && c1->borderBoxWidth() == 30 && c1->borderBoxHeight() == 10);
    CHECK(c2->x() == 30 && c2->borderBoxWidth() == 40);
    // Controls (C families): a progress bar takes its width; a text field gets its inner editor and a height.
    auto* progress = rendererOf<RenderBox>(*document, "pr");
    CHECK(progress->borderBoxWidth() == 60 && progress->borderBoxHeight() > 0); // The theme may set the height.
    auto* field = rendererOf<RenderBox>(*document, "in");
    CHECK(field->borderBoxWidth() >= 50 && field->borderBoxHeight() > 0 && field->firstChild());

    // Paint: the grid's children (G paint family), the absolute box (B3), the float (B4) and the translucent layer (H).
    Margen::Bitmap bitmap;
    CHECK(page->paint(bitmap));
    auto red = pixel(bitmap, 15, 5), green = pixel(bitmap, 55, 15);
    CHECK(red[0] == 255 && red[1] == 0 && red[2] == 0);
    CHECK(green[0] == 0 && green[1] == 255 && green[2] == 0);
    auto blue = pixel(bitmap, 7 + 5, 20 + 9 + 6);
    CHECK(blue[0] == 0 && blue[1] == 0 && blue[2] == 255);
    auto yellow = pixel(bitmap, 12, 60 + 12);
    CHECK(yellow[0] == 255 && yellow[1] == 255 && yellow[2] == 0);
    auto grey = pixel(bitmap, 10 + 20, 90 + 20), outside = pixel(bitmap, 5, 90 + 20);
    CHECK(near(grey[0], 128) && near(grey[1], 128) && near(grey[2], 128)); // Black at half opacity over white.
    CHECK(outside[0] == 255 && outside[1] == 255 && outside[2] == 255); // The relative offset moved the layer right.
    auto magenta = pixel(bitmap, 90, 135), cyan = pixel(bitmap, 60, 145), maroon = pixel(bitmap, 15, 155);
    CHECK(magenta[0] == 255 && magenta[1] == 0 && magenta[2] == 255); // Flex item, painted by the F paint family.
    CHECK(cyan[0] == 0 && cyan[1] == 255 && cyan[2] == 255);
    CHECK(maroon[0] == 128 && maroon[1] == 0 && maroon[2] == 0); // Table cell, painted by the T paint family.

    // 2. RenderGrid with fake families: the forwarders call the family and return its answer.
    {
        services->detachRenderer(*grid);
        GridLog log;
        auto fake = RenderStageServices::create();
        CHECK(fake->installLayout(adoptRef(*new LayoutCapability)) == RenderStageStatus::Ok);
        CHECK(fake->installPaint(adoptRef(*new PaintCapability)) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderGridLayoutClient>(adoptRef(*new FakeGridLayout(log)), RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(fake->installFamily<RenderGridPaintClient>(adoptRef(*new FakeGridPaint(log)), RenderStageKind::Paint) == RenderStageStatus::Ok);
        {
            RenderStageRendererBinding binding(fake, *grid);
            grid->layoutBlock(RelayoutChildren::Yes, LayoutUnit(77));
            CHECK(log.layouts == 1 && log.renderer == grid && log.pageLogicalHeight == 77);
            CHECK(g1->borderBoxWidth() == 30); // The real body did not run: the fake laid nothing out.
            CHECK(grid->willStretchItem(*g1, LogicalBoxAxis::Inline) == true);
            CHECK(log.stretches == 1 && log.item == g1);
            auto& asBox = static_cast<RenderBox&>(*grid);
            CHECK(asBox.firstLineBaseline() == LayoutUnit(4321));
            CHECK(asBox.lastLineBaseline() == LayoutUnit(8765));
            CHECK(log.baselines == 2);
            // Detaching layout revokes the family: a baseline now needs the placed items that only the detached
            // layout service could read, so the request stops instead of answering.
            CHECK(fake->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
            CHECK(log.layoutDetaches == 1);
            CHECK(crashesWhen([&] { (void)asBox.firstLineBaseline(); }));
            CHECK(crashesWhen([&] { grid->layoutBlock(RelayoutChildren::No, LayoutUnit()); }));
            CHECK(log.baselines == 2 && log.layouts == 1);
        }
        CHECK(log.layoutDetaches == 1 && log.paintDetaches == 1); // Once per renderer.

        // A context that never had a layout service: no item was ever placed there, so there is no baseline.
        auto paintOnly = RenderStageServices::create();
        CHECK(paintOnly->installPaint(adoptRef(*new PaintCapability)) == RenderStageStatus::Ok);
        {
            RenderStageRendererBinding binding(paintOnly, *grid);
            CHECK(!static_cast<RenderBox&>(*grid).firstLineBaseline());
            CHECK(!static_cast<RenderBox&>(*grid).lastLineBaseline());
        }

        // Back in the integrated context, the integrated families answer again.
        CHECK(services->attachRenderer(*grid) == RenderStageStatus::Ok);
        document->getElementById(WTF::String::fromUTF8("g"))->setAttribute(HTMLNames::styleAttr, AtomString("grid-template-columns:20px 60px"_s));
        page->layout();
        CHECK(g2->x() == 20 && g2->borderBoxWidth() == 60);
        CHECK(log.layouts == 1 && log.baselines == 2); // The fake never hears of it again.
    }
    document = nullptr;
    page = nullptr;

    // 3. Changes after layout.
    checkLayoutAfterChanges(engine);
    std::puts("G5 families GREEN: G, H, B3, B4, F, T and C families installed in the integrated engine (no compositing service), their layout and paint bodies give the expected geometry and pixels, RenderGrid forwarders dispatch to fake families, a grid baseline without layout is none and stops after layout was detached, and grid lanes, flex and grid containers that change after a layout get the layout of a page written that way");
}
