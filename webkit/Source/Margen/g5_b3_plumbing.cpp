// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "margen/margen.h"
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/HTMLNames.h>
#include <WebCore/LayoutAttachment.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/NullGraphicsContext.h>
#include <WebCore/Page.h>
#include <WebCore/PaintInfo.h>
#include <WebCore/RenderBlock.h>
#include <WebCore/RenderBlockStageClients.h>
#include <WebCore/RenderLayoutClient.h>
#include <WebCore/RenderPaintClient.h>
#include <WebCore/ScrollbarUpdateScope.h>
#include <wtf/RefCounted.h>
#include <cstdio>
#include <cstdlib>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
using namespace WebCore;
#define B3_CHECK(x) do { if (!(x)) { std::fprintf(stderr, "B3 FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (false)
namespace {
struct Log { unsigned layouts { 0 }; unsigned paint { 0 }; unsigned detaches { 0 }; };
class BaseLayout final : public RenderLayoutClient, public RefCounted<BaseLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void layout(RenderElement&) final { std::abort(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox&) const final { std::abort(); }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject&) final { }
};
class BasePaint final : public RenderPaintClient, public RefCounted<BasePaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void paint(RenderElement&, PaintInfo&, const LayoutPoint&) final { std::abort(); }
    void willDetachRenderer(RenderObject&) final { }
};
class FakeLayout final : public RenderBlockLayoutClient, public RefCounted<FakeLayout> {
public:
    LayoutUnit adjustLogicalLeftOffsetForLine(const RenderBlock&, LayoutUnit) final { std::abort(); }
    LayoutUnit adjustLogicalRightOffsetForLine(const RenderBlock&, LayoutUnit) final { std::abort(); }
    explicit FakeLayout(Log& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.detaches; }
    bool childrenPreventSelfCollapsing(const RenderBlock&) final { std::abort(); }
    bool isSelfCollapsingBlock(const RenderBlock&) final { std::abort(); }
    void beginUpdateScrollInfoAfterLayoutTransaction(RenderBlock&) final { std::abort(); }
    void endAndCommitUpdateScrollInfoAfterLayoutTransaction(RenderBlock&) final { std::abort(); }
    std::optional<ScrollbarUpdateScope> updateScrollInfoAfterLayout(RenderBlock&) final { std::abort(); }
    void relayoutRenderBlockForScrollbarChange(RenderBlock&) final { std::abort(); }
    void layout(RenderBlock&) final { std::abort(); }
    void preparePaginationBeforeBlockLayout(RenderBlock&,  RelayoutChildren&) final { std::abort(); }
    bool recomputeLogicalWidth(RenderBlock&) final { std::abort(); }
    void layoutBlock(RenderBlock&,  RelayoutChildren,  LayoutUnit) final { std::abort(); }
    void computeInFlowOverflow(RenderBlock&,  LayoutRect,  OptionSet<RenderBlock::ComputeOverflowOptions>) final { std::abort(); }
    void addOverflowFromOutOfFlowBoxes(RenderBlock&) final { std::abort(); }
    void setLogicalLeftForChild(RenderBlock&,  RenderBox& child,  LayoutUnit logicalLeft,  RenderBlock::ApplyLayoutDeltaMode) final { child.setX(logicalLeft); }
    void setLogicalTopForChild(RenderBlock&,  RenderBox&,  LayoutUnit,  RenderBlock::ApplyLayoutDeltaMode) final { std::abort(); }
    void updateBlockChildDirtyBitsBeforeLayout(RenderBlock&,  RelayoutChildren,  RenderBox&) final { std::abort(); }
    void simplifiedNormalFlowLayout(RenderBlock&) final { std::abort(); }
    bool canPerformSimplifiedLayout(const RenderBlock&) final { std::abort(); }
    bool simplifiedLayout(RenderBlock&) final { std::abort(); }
    void markFixedPositionBoxForLayoutIfNeeded(RenderBlock&,  RenderBox&) final { std::abort(); }
    std::pair<LayoutUnit, LayoutUnit> intrinsicLogicalMarginStartAndEnd(const RenderBlock&,  const RenderBox&) final { std::abort(); }
    void layoutOutOfFlowBox(RenderBlock&,  RenderBox&,  RelayoutChildren,  bool) final { std::abort(); }
    void layoutOutOfFlowBoxes(RenderBlock& renderer,  RelayoutChildren,  bool) final { ++m_log.layouts; renderer.setLogicalLeftForChild(*renderer.firstChildBox(), LayoutUnit(137)); }
    void markOutOfFlowBoxesForLayout(RenderBlock&) final { std::abort(); }
    void markForPaginationRelayoutIfNeeded(RenderBlock&) final { std::abort(); }
    TrackedRendererListHashSet* outOfFlowBoxes(const RenderBlock&) final { std::abort(); }
    void addOutOfFlowBox(RenderBlock&,  RenderBox&) final { std::abort(); }
    void removeOutOfFlowBox(const RenderBox&) final { std::abort(); }
    void removeOutOfFlowBoxes(RenderBlock&,  const RenderBlock*,  RenderBlock::ContainingBlockState) final { std::abort(); }
    void addPercentHeightDescendant(RenderBlock&,  RenderBox&) final { std::abort(); }
    void removePercentHeightDescendant(RenderBox&) final { std::abort(); }
    TrackedRendererListHashSet* percentHeightDescendants(const RenderBlock&) final { std::abort(); }
    void clearPercentHeightDescendantsFrom(RenderBox&) final { std::abort(); }
    bool willStretchItem(const RenderBlock&,  const RenderBox&,  LogicalBoxAxis,  StretchingMode) final { std::abort(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBlock&) final { std::abort(); }
    void computeIntrinsicLogicalWidthContributions(RenderBlock&) final { std::abort(); }
    std::pair<LayoutUnit, LayoutUnit> computeBlockIntrinsicLogicalWidths(const RenderBlock&) final { std::abort(); }
    std::pair<LayoutUnit, LayoutUnit> computeChildIntrinsicLogicalWidths(const RenderBlock&,  RenderBox&) final { std::abort(); }
    LayoutUnit offsetFromLogicalTopOfFirstPage(const RenderBlock&) final { std::abort(); }
    RenderFragmentContainer* fragmentAtBlockOffset(const RenderBlock&,  LayoutUnit) final { std::abort(); }
    bool childBoxIsUnsplittableForFragmentation(const RenderBlock&,  const RenderBox&) final { std::abort(); }
    void computeFragmentRangeForBoxChild(const RenderBlock&,  const RenderBox&) final { std::abort(); }
    void estimateFragmentRangeForBoxChild(const RenderBlock&,  const RenderBox&) final { std::abort(); }
    bool updateFragmentRangeForBoxChild(const RenderBlock&,  const RenderBox&) final { std::abort(); }
    bool hasDefiniteLogicalHeight(const RenderBlock&) final { std::abort(); }
    bool hasDefiniteLogicalHeightForPercentageResolutionFromStyle(const RenderBlock&) final { std::abort(); }
    std::optional<LayoutUnit> availableLogicalHeightForPercentageComputation(const RenderBlock&) final { return LayoutUnit(731); }
    void layoutExcludedChildren(RenderBlock&,  RelayoutChildren) final { std::abort(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidthsForFieldsetLegend(const RenderBlock&) final { std::abort(); }
    LayoutSize intrinsicSize(const RenderBlock&) final { std::abort(); }
    void updateInFlowDescendantTransformsAfterLayout(RenderBlock&) final { std::abort(); }
    void updateOutOfFlowDescendantTransformsAfterLayout(RenderBlock&) final { std::abort(); }
private:
    Log& m_log;
};
class FakePaint final : public RenderBlockPaintClient, public RefCounted<FakePaint> {
public:
    explicit FakePaint(Log& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { ++m_log.detaches; }
    void addVisualOverflowFromTheme(RenderBlock&) final { std::abort(); }
    void paint(RenderBlock&,  PaintInfo&,  const LayoutPoint&) final { std::abort(); }
    void paintChildren(RenderBlock&,  PaintInfo&,  const LayoutPoint&,  PaintInfo&,  bool) final { std::abort(); }
    void paintObject(RenderBlock&,  PaintInfo&,  const LayoutPoint&) final { std::abort(); }
    void adjustBorderBoxRectForPainting(RenderBlock&,  LayoutRect& paintRect) final { ++m_log.paint; paintRect = LayoutRect(23, 29, 31, 37); }
    LayoutRect paintRectToClipOutFromBorder(RenderBlock&,  const LayoutRect&) final { ++m_log.paint; return LayoutRect(11, 13, 17, 19); }
    void paintExcludedChildrenInBorder(RenderBlock&,  PaintInfo&,  const LayoutPoint&) final { std::abort(); }
    void clipSelectionGaps(RenderBlock&,  RenderBlock&,  const PaintInfo&,  const LayoutPoint&,  const LayoutSize&) final { std::abort(); }
    void fillSelectionGap(RenderBlock&,  const PaintInfo&,  const LayoutRect&,  RenderElement&) final { std::abort(); }
private:
    Log& m_log;
};

static RefPtr<Document> fixtureDocument(const char* url)
{
    RefPtr<Document> result;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            result = frame->document();
    });
    return result;
}
static RenderBox& box(Document& document, const char* id)
{
    RefPtr element = document.getElementById(WTF::String::fromUTF8(id));
    B3_CHECK(element && element->renderer() && is<RenderBox>(*element->renderer()));
    return downcast<RenderBox>(*element->renderer());
}
static bool missingCapabilityCrashes(RenderBlock& block, bool paint = false)
{
    auto pid = fork();
    B3_CHECK(pid >= 0);
    if (!pid) {
        rlimit limit { 0, 0 };
        setrlimit(RLIMIT_CORE, &limit);
        if (paint)
            block.paintRectToClipOutFromBorder(LayoutRect());
        else
            block.availableLogicalHeightForPercentageComputation();
        _exit(0);
    }
    int status;
    B3_CHECK(waitpid(pid, &status, 0) == pid);
    return WIFSIGNALED(status);
}
} // namespace
void checkRenderBlockStages(Margen::Engine& engine)
{
    const char* url = "http://app.test/g5-b3";
    auto page = engine.createPage("g5-b3", 320, 240);
    B3_CHECK(page);
    B3_CHECK(page->loadHTML("<!doctype html><style>body{margin:0} #r{position:relative;width:211px;height:103px} #f{float:left;width:43px;height:29px} #a{position:absolute;left:67px;top:31px;width:37px;height:19px} #fixed{position:fixed;left:97px;top:53px;width:17px;height:23px} #sticky{position:sticky;top:7px;width:41px;height:11px} #m1{height:13px;margin-bottom:23px} #m2{height:17px;margin-top:31px}</style><div id=r><div id=f></div><div id=a></div></div><div id=fixed></div><div id=sticky></div><div id=m1></div><div id=m2></div>", url));
    page->layout();
    auto document = fixtureDocument(url);
    B3_CHECK(document);
    auto& block = downcast<RenderBlock>(box(*document, "r"));
    auto& abs = box(*document, "a");
    B3_CHECK(block.borderBoxWidth() == 211 && block.borderBoxHeight() == 103);
    B3_CHECK(box(*document, "f").borderBoxWidth() == 43 && box(*document, "f").y() == 0);
    B3_CHECK(abs.x() == 67 && abs.y() == 31);
    B3_CHECK(box(*document, "fixed").x() == 97 && box(*document, "fixed").y() == 53);
    B3_CHECK(box(*document, "sticky").borderBoxHeight() == 11);
    B3_CHECK(box(*document, "m2").y() - (box(*document, "m1").y() + box(*document, "m1").borderBoxHeight()) == 31);
    B3_CHECK(block.outOfFlowBoxes() && block.outOfFlowBoxes()->contains(abs));
    auto* integrated = renderStageServices(block);
    B3_CHECK(integrated);
    Margen::Bitmap bitmap;
    B3_CHECK(page->paint(bitmap));
    // Deliberately different replies prove the lower entry uses the bound family.
    integrated->detachRenderer(block);
    {
        // A second real layout family has its own tracking state, even for the same renderer.
        auto independent = RenderStageServices::create();
        B3_CHECK(independent->installLayout(adoptRef(*new BaseLayout)) == RenderStageStatus::Ok);
        installRenderBlockLayoutFamily(independent);
        RenderStageRendererBinding binding(independent, block);
        B3_CHECK(!block.outOfFlowBoxes());
        B3_CHECK(!block.percentHeightDescendants());
    }
    Log log;
    auto explicitContext = RenderStageServices::create();
    B3_CHECK(explicitContext->installLayout(adoptRef(*new BaseLayout)) == RenderStageStatus::Ok);
    B3_CHECK(explicitContext->installPaint(adoptRef(*new BasePaint)) == RenderStageStatus::Ok);
    B3_CHECK(explicitContext->installFamily<RenderBlockLayoutClient>(adoptRef(*new FakeLayout(log)), RenderStageKind::Layout) == RenderStageStatus::Ok);
    B3_CHECK(explicitContext->installFamily<RenderBlockPaintClient>(adoptRef(*new FakePaint(log)), RenderStageKind::Paint) == RenderStageStatus::Ok);
    {
        RenderStageRendererBinding binding(explicitContext, block);
        B3_CHECK(block.availableLogicalHeightForPercentageComputation() == LayoutUnit(731));
        auto originalX = block.firstChildBox()->x();
        block.RenderBlock::layoutOutOfFlowBoxes(RelayoutChildren::No);
        B3_CHECK(log.layouts == 1 && block.firstChildBox()->x() == 137);
        block.firstChildBox()->setX(originalX);
        LayoutRect rect;
        block.adjustBorderBoxRectForPainting(rect);
        B3_CHECK(rect == LayoutRect(23, 29, 31, 37));
        B3_CHECK(block.paintRectToClipOutFromBorder(LayoutRect()) == LayoutRect(11, 13, 17, 19));
        B3_CHECK(log.paint == 2);
        B3_CHECK(explicitContext->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
        B3_CHECK(log.detaches == 1);
        B3_CHECK(missingCapabilityCrashes(block));
        B3_CHECK(explicitContext->detachService(RenderStageKind::Paint) == RenderStageStatus::Ok);
        B3_CHECK(log.detaches == 2);
        B3_CHECK(missingCapabilityCrashes(block, true));
    }
    B3_CHECK(log.detaches == 2);
    B3_CHECK(integrated->attachRenderer(block) == RenderStageStatus::Ok);
    B3_CHECK(block.availableLogicalHeightForPercentageComputation() != LayoutUnit(731));
    B3_CHECK(block.outOfFlowBoxes() && block.outOfFlowBoxes()->contains(abs));
    B3_CHECK(log.layouts == 1 && log.paint == 2);
    std::puts("G5 B3 plumbing GREEN: block/float/position/margin geometry, distinctive layout/paint dispatch, detach/rebind");
}
