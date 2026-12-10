// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "margen/margen.h"
#include "BorderShape.h"
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/FloatRoundedRect.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/LayoutAttachment.h>
#include <WebCore/NullGraphicsContext.h>
#include <WebCore/Page.h>
#include <WebCore/PaintInfo.h>
#include <WebCore/RenderBox.h>
#include <WebCore/RenderBoxModelObjectInlines.h>
#include <WebCore/RenderBoxModelStageClients.h>
#include <WebCore/RenderLayoutClient.h>
#include <WebCore/RenderPaintClient.h>
#include <wtf/RefCounted.h>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "B2 FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)
using namespace WebCore;
namespace {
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
struct Log { unsigned positions { 0 }; unsigned images { 0 }; unsigned paints { 0 }; unsigned layoutDetached { 0 }; unsigned paintDetached { 0 }; };
class LayoutProbe final : public RenderBoxModelLayoutClient, public RefCounted<LayoutProbe> {
public:
    explicit LayoutProbe(Log& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    LayoutSize relativePositionOffset(const RenderBoxModelObject&) final { ++m_log.positions; return { 137, 251 }; }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject&, const Style::PreferredSize&) final { CHECK(false); return nullptr; }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject&, const Style::MinimumSize&) final { CHECK(false); return nullptr; }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject&, const Style::MaximumSize&) final { CHECK(false); return nullptr; }
    LayoutSize calculateImageIntrinsicDimensions(const RenderBoxModelObject&, Style::Image*, const LayoutSize&, RenderBoxModelObject::ScaleByUsedZoom) final { ++m_log.images; return { 113, 227 }; }
    void removeOutOfFlowBoxesIfNeededOnStyleChange(RenderBoxModelObject&, RenderBlock&, const Style::ComputedStyle&, const Style::ComputedStyle&) final { CHECK(false); }
    void willDetachRenderer(RenderObject&) final { ++m_log.layoutDetached; }
private:
    Log& m_log;
};
class PaintProbe final : public RenderBoxModelPaintClient, public RefCounted<PaintProbe> {
public:
    explicit PaintProbe(Log& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    DecodingMode decodingModeForImageDraw(const RenderBoxModelObject&, const Image&, const PaintInfo&) final { CHECK(false); return DecodingMode { }; }
    InterpolationQuality chooseInterpolationQuality(const RenderBoxModelObject&, GraphicsContext&, Image&, const void*, const LayoutSize&) final { CHECK(false); return InterpolationQuality { }; }
    void paintMaskForTextFillBox(RenderBoxModelObject&, GraphicsContext&, const FloatRect&, const InlineIterator::InlineBoxIterator&, const LayoutRect&) final { CHECK(false); }
    bool fixedBackgroundPaintsInLocalCoordinates(const RenderBoxModelObject&) final { ++m_log.paints; return true; }
    bool hasRunningAcceleratedAnimations(const RenderBoxModelObject&) final { ++m_log.paints; return true; }
    void rendererWillBeDestroyed(RenderBoxModelObject&) final { CHECK(false); }
    void willDetachRenderer(RenderObject&) final { ++m_log.paintDetached; }
private:
    Log& m_log;
};
}

void checkRenderBoxModelStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-b2";
    auto page = engine.createPage("g5-b2", 320, 240); CHECK(page);
    CHECK(page->loadHTML("<!doctype html><style>body{margin:0}#p{width:200px;height:100px}#b{position:relative;left:17px;top:23px;width:61px;height:37px;padding:7px;border:3px solid blue;border-radius:13px;outline:2px solid green;box-shadow:4px 5px 6px red;background:yellow}</style><div id=p><div id=b>box</div></div>", url));
    page->layout();
    RefPtr<Document> document;
    Page::forEachPage([&](Page& p) {
        auto* frame = p.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url)) document = frame->document();
    });
    CHECK(document);
    auto element = document->getElementById(WTF::String::fromUTF8("b")); CHECK(element);
    auto* box = dynamicDowncast<RenderBox>(element->renderer()); CHECK(box);
    auto before = renderBoxModelLayoutCounters();
    CHECK(box->relativePositionOffset() == LayoutSize(17, 23));
    CHECK(renderBoxModelLayoutCounters().operations == before.operations + 1);
    CHECK(box->borderBoxWidth() == 81 && box->borderBoxHeight() == 57);
    CHECK(box->paddingLeft() == 7 && box->borderLeft() == 3);
    auto shape = BorderShape::shapeForBorderRect(box->style(), { 0, 0, 81, 57 });
    CHECK(shape.borderRect() == LayoutRect(0, 0, 81, 57));
    CHECK(shape.innerEdgeRect() == LayoutRect(3, 3, 75, 51));
    CHECK(shape.radii().topLeft() == LayoutSize(13, 13));
    CHECK(box->borderShapeForContentClipping({ 0, 0, 81, 57 }).innerEdgeRect() == LayoutRect(10, 10, 61, 37));
    auto paintBefore = renderBoxModelPaintCounters();
    CHECK(!box->fixedBackgroundPaintsInLocalCoordinates());
    CHECK(!box->hasRunningAcceleratedAnimations());
    CHECK(renderBoxModelPaintCounters().operations == paintBefore.operations + 2);
    Margen::Bitmap bitmap; CHECK(page->paint(bitmap));
    NullGraphicsContext context;
    shape.clipToOuterShape(context, 1);
    shape.clipOutInnerShape(context, 1);

    auto* automatic = renderStageServices(*box); CHECK(automatic);
    automatic->detachRenderer(*box);
    Log log;
    auto explicitServices = RenderStageServices::create();
    CHECK(explicitServices->installLayout(adoptRef(*new LayoutCapability)) == RenderStageStatus::Ok);
    CHECK(explicitServices->installPaint(adoptRef(*new PaintCapability)) == RenderStageStatus::Ok);
    CHECK(explicitServices->installFamily<RenderBoxModelLayoutClient>(adoptRef(*new LayoutProbe(log)), RenderStageKind::Layout) == RenderStageStatus::Ok);
    CHECK(explicitServices->installFamily<RenderBoxModelPaintClient>(adoptRef(*new PaintProbe(log)), RenderStageKind::Paint) == RenderStageStatus::Ok);
    {
        RenderStageRendererBinding binding(explicitServices, *box);
        CHECK(box->relativePositionOffset() == LayoutSize(137, 251));
        CHECK(box->calculateImageIntrinsicDimensions(nullptr, { 19, 31 }, RenderBoxModelObject::ScaleByUsedZoom::Yes) == LayoutSize(113, 227));
        CHECK(log.positions == 1 && log.images == 1);
        CHECK(box->fixedBackgroundPaintsInLocalCoordinates());
        CHECK(box->hasRunningAcceleratedAnimations());
        CHECK(log.paints == 2);
        auto layoutHandle = explicitServices->family<RenderBoxModelLayoutClient>();
        auto paintHandle = explicitServices->family<RenderBoxModelPaintClient>();
        CHECK(layoutHandle && paintHandle);
        CHECK(explicitServices->detachService(RenderStageKind::Paint) == RenderStageStatus::Ok);
        CHECK(!paintHandle && layoutHandle);
        CHECK(!box->hasRunningAcceleratedAnimations());
        CHECK(log.paintDetached == 1);
        CHECK(explicitServices->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(!layoutHandle && log.layoutDetached == 1);
    }
    CHECK(log.paintDetached == 1 && log.layoutDetached == 1);
    CHECK(automatic->attachRenderer(*box) == RenderStageStatus::Ok);
    CHECK(box->relativePositionOffset() == LayoutSize(17, 23));
    CHECK(!box->fixedBackgroundPaintsInLocalCoordinates());
    CHECK(!box->hasRunningAcceleratedAnimations());
    auto cleanupBefore = renderBoxModelPaintCounters().cleanups;
    document = nullptr;
    CHECK(page->loadHTML("<p>replacement</p>", "http://app.test/g5-b2-next"));
    page->layout();
    CHECK(renderBoxModelPaintCounters().cleanups > cleanupBefore);
    std::puts("G5 B2 plumbing GREEN: positioning, border/padding/radii, paint dispatch, detach/rebind and cleanup");
}
