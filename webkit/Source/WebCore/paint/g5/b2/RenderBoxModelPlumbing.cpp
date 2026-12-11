// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "margen/margen.h"
#include "BorderShape.h"
#include <WebCore/Color.h>
#include <WebCore/ContainerNodeInlines.h>
#include <WebCore/Document.h>
#include <WebCore/Element.h>
#include <WebCore/FloatRoundedRect.h>
#include <WebCore/GraphicsContext.h>
#include <WebCore/Image.h>
#include "InlineIteratorInlineBox.h"
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/LayoutAttachment.h>
#include <WebCore/Page.h>
#include <WebCore/PaintInfo.h>
#include <WebCore/RenderBlock.h>
#include <WebCore/RenderBox.h>
#include <WebCore/RenderBoxModelObjectInlines.h>
#include <WebCore/RenderBoxModelStageClients.h>
#include <WebCore/RenderLayoutClient.h>
#include <WebCore/RenderPaintClient.h>
#include <wtf/RefCounted.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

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
// Every argument a probe receives is recorded, so the plumbing asserts the typed dispatch passes the
// renderer and the exact operands through and returns the probe's own (distinctive) answer.
struct Log {
    unsigned positions { 0 }; unsigned images { 0 }; unsigned paints { 0 }; unsigned layoutDetached { 0 }; unsigned paintDetached { 0 };
    RenderBlock* autoHeightResult[3] { nullptr, nullptr, nullptr };
    unsigned autoHeightCalls[3] { 0, 0, 0 };
    const void* autoHeightRenderer[3] { nullptr, nullptr, nullptr };
    const void* autoHeightOperand[3] { nullptr, nullptr, nullptr };
    unsigned outOfFlow { 0 };
    const void* outOfFlowRenderer { nullptr }; const void* outOfFlowBlock { nullptr }; const void* outOfFlowOld { nullptr }; const void* outOfFlowNew { nullptr };
    unsigned decodes { 0 };
    const void* decodeRenderer { nullptr }; const void* decodeImage { nullptr }; const void* decodeInfo { nullptr };
    unsigned qualities { 0 };
    const void* qualityRenderer { nullptr }; const void* qualityContext { nullptr }; const void* qualityImage { nullptr }; const void* qualityLayer { nullptr };
    LayoutSize qualitySize;
    unsigned masks { 0 };
    const void* maskRenderer { nullptr }; const void* maskContext { nullptr };
    FloatRect maskPaintRect; LayoutRect maskScrolledRect; bool maskHasBox { true };
};
class LayoutProbe final : public RenderBoxModelLayoutClient, public RefCounted<LayoutProbe> {
public:
    explicit LayoutProbe(Log& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    LayoutSize relativePositionOffset(const RenderBoxModelObject&) final { ++m_log.positions; return { 137, 251 }; }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::PreferredSize& size) final { return recordAutoHeight(0, renderer, &size); }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::MinimumSize& size) final { return recordAutoHeight(1, renderer, &size); }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::MaximumSize& size) final { return recordAutoHeight(2, renderer, &size); }
    LayoutSize calculateImageIntrinsicDimensions(const RenderBoxModelObject&, Style::Image*, const LayoutSize&, RenderBoxModelObject::ScaleByUsedZoom) final { ++m_log.images; return { 113, 227 }; }
    void removeOutOfFlowBoxesIfNeededOnStyleChange(RenderBoxModelObject& renderer, RenderBlock& block, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle) final
    {
        ++m_log.outOfFlow;
        m_log.outOfFlowRenderer = &renderer; m_log.outOfFlowBlock = &block; m_log.outOfFlowOld = &oldStyle; m_log.outOfFlowNew = &newStyle;
    }
    void willDetachRenderer(RenderObject&) final { ++m_log.layoutDetached; }
private:
    RenderBlock* recordAutoHeight(unsigned slot, const RenderBoxModelObject& renderer, const void* operand)
    {
        ++m_log.autoHeightCalls[slot];
        m_log.autoHeightRenderer[slot] = &renderer; m_log.autoHeightOperand[slot] = operand;
        return m_log.autoHeightResult[slot];
    }
    Log& m_log;
};
class PaintProbe final : public RenderBoxModelPaintClient, public RefCounted<PaintProbe> {
public:
    explicit PaintProbe(Log& log) : m_log(log) { }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    DecodingMode decodingModeForImageDraw(const RenderBoxModelObject& renderer, const Image& image, const PaintInfo& info) final
    {
        ++m_log.decodes;
        m_log.decodeRenderer = &renderer; m_log.decodeImage = &image; m_log.decodeInfo = &info;
        return DecodingMode::Asynchronous;
    }
    InterpolationQuality chooseInterpolationQuality(const RenderBoxModelObject& renderer, GraphicsContext& context, Image& image, const void* layer, const LayoutSize& size) final
    {
        ++m_log.qualities;
        m_log.qualityRenderer = &renderer; m_log.qualityContext = &context; m_log.qualityImage = &image; m_log.qualityLayer = layer; m_log.qualitySize = size;
        return InterpolationQuality::DoNotInterpolate;
    }
    void paintMaskForTextFillBox(RenderBoxModelObject& renderer, GraphicsContext& context, const FloatRect& paintRect, const InlineIterator::InlineBoxIterator& inlineBox, const LayoutRect& scrolledPaintRect) final
    {
        ++m_log.masks;
        m_log.maskRenderer = &renderer; m_log.maskContext = &context; m_log.maskPaintRect = paintRect; m_log.maskScrolledRect = scrolledPaintRect; m_log.maskHasBox = !!inlineBox;
    }
    bool fixedBackgroundPaintsInLocalCoordinates(const RenderBoxModelObject&) final { ++m_log.paints; return true; }
    bool hasRunningAcceleratedAnimations(const RenderBoxModelObject&) final { ++m_log.paints; return true; }
    void rendererWillBeDestroyed(RenderBoxModelObject&) final { CHECK(false); }
    void willDetachRenderer(RenderObject&) final { ++m_log.paintDetached; }
private:
    Log& m_log;
};
// Records the GraphicsContext operations that the BorderShape drawing calls issue.
struct Op {
    enum class Kind { Clip, ClipOut, ClipRounded, ClipOutRounded, FillRect, FillRounded, FillRoundedHole };
    Kind kind; FloatRect rect; FloatSize topLeft; FloatRect hole; Color color;
};
class RecordingContext final : public GraphicsContext {
public:
    std::vector<Op> ops;
    void clip(const FloatRect& rect) final { ops.push_back({ Op::Kind::Clip, rect, { }, { }, { } }); }
    void clipOut(const FloatRect& rect) final { ops.push_back({ Op::Kind::ClipOut, rect, { }, { }, { } }); }
    void clipRoundedRect(const FloatRoundedRect& rounded) final { ops.push_back({ Op::Kind::ClipRounded, rounded.rect(), rounded.radii().topLeft(), { }, { } }); }
    void clipOutRoundedRect(const FloatRoundedRect& rounded) final { ops.push_back({ Op::Kind::ClipOutRounded, rounded.rect(), rounded.radii().topLeft(), { }, { } }); }
    void fillRect(const FloatRect& rect, const Color& color) final { ops.push_back({ Op::Kind::FillRect, rect, { }, { }, color }); }
    void fillRoundedRect(const FloatRoundedRect& rounded, const Color& color, BlendMode = BlendMode::Normal) final { ops.push_back({ Op::Kind::FillRounded, rounded.rect(), rounded.radii().topLeft(), { }, color }); }
    void fillRectWithRoundedHole(const FloatRect& outer, const FloatRoundedRect& hole, const Color& color) final { ops.push_back({ Op::Kind::FillRoundedHole, outer, hole.radii().topLeft(), hole.rect(), color }); }
    bool paintingDisabled() const final { return false; }
    bool performingPaintInvalidation() const final { return false; }
    bool invalidatingControlTints() const final { return false; }
    bool invalidatingImagesWithAsyncDecodes() const final { return false; }
    bool detectingContentfulPaint() const final { return false; }

    void didUpdateState(GraphicsContextState&) final { }

    void drawNativeImage(const NativeImage&, const FloatRect&, const FloatRect&, ImagePaintingOptions) final { }

    void drawSystemImage(SystemImage&, const FloatRect&) final { };

    void drawPattern(const NativeImage&, const FloatRect&, const FloatRect&, const AffineTransform&, const FloatPoint&, const FloatSize&, ImagePaintingOptions) final { }

    IntRect clipBounds() const final { return { }; }

#if USE(CG)
    void applyStrokePattern() final { }
    void applyFillPattern() final { }
    void drawPath(const Path&) final { }
#endif

    void drawRect(const FloatRect&, float = 1) final { }
    void drawLine(const FloatPoint&, const FloatPoint&) final { }
    void drawEllipse(const FloatRect&) final { }
    void fillPath(const Path&) final { }
    void strokePath(const Path&) final { }
    void fillRect(const FloatRect&, RequiresClipToRect) final { }
    void fillRect(const FloatRect&, Gradient&, const AffineTransform&, RequiresClipToRect) final { }
    void fillRoundedRectImpl(const FloatRoundedRect&, const Color&) final { }
    void strokeRect(const FloatRect&, float) final { }
    void clipPath(const Path&, WindRule = WindRule::EvenOdd) final { }
    void drawLinesForText(const FloatPoint&, float, std::span<const FloatSegment>, bool, bool, StrokeStyle) final { }
    void setLineCap(LineCap) final { }
    void setLineDash(const DashArray&, float) final { }
    void setLineJoin(LineJoin) final { }
    void setMiterLimit(float) final { }
    void clipOut(const Path&) final { }
    void scale(const FloatSize&) final { }
    void rotate(float) final { }
    void translate(float, float) final { }
    void concatCTM(const AffineTransform&) final { }
    void setCTM(const AffineTransform&) final { }
    AffineTransform getCTM(IncludeDeviceScale = PossiblyIncludeDeviceScale) const final { return { }; }
    void clearRect(const FloatRect&) final { }
    void resetClip() final { }
    void save(GraphicsContextState::Purpose = GraphicsContextState::Purpose::SaveRestore) final { }
    void restore(GraphicsContextState::Purpose = GraphicsContextState::Purpose::SaveRestore) final { }

    void drawRaisedEllipse(const FloatRect&, const Color&, const Color&) final { }

    FloatSize drawText(const FontCascade&, const TextRun&, const FloatPoint&, unsigned = 0, std::optional<unsigned> = std::nullopt) final { return { }; }

    void drawPreparedGlyphRun(const PreparedGlyphRun&, const FloatPoint&) final { }
    bool skipsTextDrawing() const final { return true; }
    void drawGlyphs(const PaintFont&, std::span<const GlyphBufferGlyph>, std::span<const GlyphBufferAdvance>, const FloatPoint&, FontSmoothingMode) final { }
    void drawDisplayList(const DisplayList::DisplayList&, ControlFactory&) final { }

    void drawEmphasisMarks(const FontCascade&, const TextRun&, const AtomString&, const FloatPoint&, unsigned = 0, std::optional<unsigned> = std::nullopt) final { }
    void drawBidiText(const FontCascade&, const TextRun&, const FloatPoint&, FontCascade::CustomFontNotReadyAction = FontCascade::CustomFontNotReadyAction::DoNotPaintIfFontNotReady) final { }

    void drawDotsForDocumentMarker(const FloatRect&, DocumentMarkerLineStyle) final { }

    ImageDrawResult drawImage(Image&, const FloatRect&, const FloatRect&, ImagePaintingOptions = { ImageOrientation::Orientation::FromImage }) final { return ImageDrawResult::DidNothing; }

    ImageDrawResult drawTiledImage(Image&, const FloatRect&, const FloatPoint&, const FloatSize&, const FloatSize&, ImagePaintingOptions = { }) final { return ImageDrawResult::DidNothing; }
    ImageDrawResult drawTiledImage(Image&, const FloatRect&, const FloatRect&, const FloatSize&, Image::TileRule, Image::TileRule, ImagePaintingOptions = { }) final { return ImageDrawResult::DidNothing; }

    void drawFocusRing(const Path&, float, const Color&, float) final { }
    void drawFocusRing(const Vector<FloatRect>&, float, const Color&, float) final { }

    void drawImageBuffer(ImageBuffer&, const FloatRect&, const FloatRect&, ImagePaintingOptions = { }) final { }

    void clipToImageBuffer(ImageBuffer&, const FloatRect&) final { }

    void fillRect(const FloatRect&, Gradient&) final { }
    void fillRect(const FloatRect&, const Color&, CompositeOperator, BlendMode = BlendMode::Normal) final { }


#if ENABLE(VIDEO)
    void drawVideoFrame(const VideoFrame&, const FloatRect&, ImageOrientation, bool) final { }
#endif

};
bool isOp(const Op& op, Op::Kind kind, const FloatRect& rect, const FloatSize& topLeft, const Color& color = { })
{
    return op.kind == kind && op.rect == rect && op.topLeft == topLeft && op.color == color;
}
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

    // BorderShape drawing calls: the recorded context operations and operands.
    RecordingContext context;
    const Color fill { SRGBA<uint8_t> { 17, 34, 51, 255 } };
    shape.clipToOuterShape(context, 1);
    shape.clipToInnerShape(context, 1);
    shape.clipOutOuterShape(context, 1);
    shape.clipOutInnerShape(context, 1);
    shape.fillOuterShape(context, fill, 1);
    shape.fillInnerShape(context, fill, 1);
    shape.fillRectWithInnerHoleShape(context, LayoutRect(-5, -6, 91, 70), fill, 1);
    const FloatRect outerRect { 0, 0, 81, 57 }, innerRect { 3, 3, 75, 51 };
    CHECK(context.ops.size() == 7);
    CHECK(isOp(context.ops[0], Op::Kind::ClipRounded, outerRect, { 13, 13 }));
    CHECK(isOp(context.ops[1], Op::Kind::ClipRounded, innerRect, { 10, 10 }));
    CHECK(isOp(context.ops[2], Op::Kind::ClipOutRounded, outerRect, { 13, 13 }));
    CHECK(isOp(context.ops[3], Op::Kind::ClipOutRounded, innerRect, { 10, 10 }));
    CHECK(isOp(context.ops[4], Op::Kind::FillRounded, outerRect, { 13, 13 }, fill));
    CHECK(isOp(context.ops[5], Op::Kind::FillRounded, innerRect, { 10, 10 }, fill));
    CHECK(context.ops[6].kind == Op::Kind::FillRoundedHole && context.ops[6].rect == FloatRect(-5, -6, 91, 70) && context.ops[6].hole == innerRect && context.ops[6].topLeft == FloatSize(10, 10) && context.ops[6].color == fill);
    auto* parentBlock = dynamicDowncast<RenderBlock>(box->parent()); CHECK(parentBlock);
    auto squareShape = BorderShape::shapeForBorderRect(parentBlock->style(), { 0, 0, 200, 100 });
    context.ops.clear();
    squareShape.clipToOuterShape(context, 1);
    squareShape.clipOutOuterShape(context, 1);
    squareShape.fillOuterShape(context, fill, 1);
    CHECK(context.ops.size() == 3);
    CHECK(isOp(context.ops[0], Op::Kind::Clip, { 0, 0, 200, 100 }, { }));
    CHECK(isOp(context.ops[1], Op::Kind::ClipOut, { 0, 0, 200, 100 }, { }));
    CHECK(isOp(context.ops[2], Op::Kind::FillRect, { 0, 0, 200, 100 }, { }, fill));
    // Integrated decoding mode of a non-bitmap image is synchronous (the probe below answers Asynchronous).
    PaintInfo integratedInfo(context, LayoutRect { 0, 0, 9, 9 }, PaintPhase::Foreground, PaintBehavior::Normal);
    paintBefore = renderBoxModelPaintCounters();
    CHECK(box->decodingModeForImageDraw(Image::nullImage(), integratedInfo) == DecodingMode::Synchronous);
    CHECK(renderBoxModelPaintCounters().operations == paintBefore.operations + 1);

    auto* automatic = renderStageServices(*box); CHECK(automatic);
    automatic->detachRenderer(*box);
    Log log;
    auto* grandParentBlock = parentBlock->containingBlock(); CHECK(grandParentBlock);
    auto* rootBlock = grandParentBlock->containingBlock(); CHECK(rootBlock);
    log.autoHeightResult[0] = parentBlock; log.autoHeightResult[1] = grandParentBlock; log.autoHeightResult[2] = rootBlock;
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

        // The three auto-height lookups: each overload reaches its own probe entry with the renderer and operand.
        auto preferred = box->style().logicalHeight();
        auto minimum = box->style().logicalMinHeight();
        auto maximum = box->style().logicalMaxHeight();
        CHECK(box->containingBlockForAutoHeightDetection(preferred) == parentBlock);
        CHECK(box->containingBlockForAutoHeightDetection(minimum) == grandParentBlock);
        CHECK(box->containingBlockForAutoHeightDetection(maximum) == rootBlock);
        CHECK(log.autoHeightCalls[0] == 1 && log.autoHeightCalls[1] == 1 && log.autoHeightCalls[2] == 1);
        CHECK(log.autoHeightRenderer[0] == box && log.autoHeightRenderer[1] == box && log.autoHeightRenderer[2] == box);
        CHECK(log.autoHeightOperand[0] == &preferred && log.autoHeightOperand[1] == &minimum && log.autoHeightOperand[2] == &maximum);

        // Out-of-flow removal on a style change.
        box->removeOutOfFlowBoxesIfNeededOnStyleChange(*parentBlock, box->style(), parentBlock->style());
        CHECK(log.outOfFlow == 1);
        CHECK(log.outOfFlowRenderer == box && log.outOfFlowBlock == parentBlock && log.outOfFlowOld == &box->style() && log.outOfFlowNew == &parentBlock->style());

        // Decoding mode, interpolation quality and text-fill mask.
        PaintInfo probeInfo(context, LayoutRect { 0, 0, 5, 5 }, PaintPhase::Foreground, PaintBehavior::Normal);
        CHECK(box->decodingModeForImageDraw(Image::nullImage(), probeInfo) == DecodingMode::Asynchronous);
        CHECK(log.decodes == 1 && log.decodeRenderer == box && log.decodeImage == &Image::nullImage() && log.decodeInfo == &probeInfo);
        int layerToken = 0;
        CHECK(box->chooseInterpolationQuality(context, Image::nullImage(), &layerToken, LayoutSize(41, 43)) == InterpolationQuality::DoNotInterpolate);
        CHECK(log.qualities == 1 && log.qualityRenderer == box && log.qualityContext == &context && log.qualityImage == &Image::nullImage() && log.qualityLayer == &layerToken && log.qualitySize == LayoutSize(41, 43));
        InlineIterator::InlineBoxIterator noBox;
        box->paintMaskForTextFillBox(context, FloatRect(3, 5, 7, 11), noBox, LayoutRect(13, 17, 19, 23));
        CHECK(log.masks == 1 && log.maskRenderer == box && log.maskContext == &context && log.maskPaintRect == FloatRect(3, 5, 7, 11) && log.maskScrolledRect == LayoutRect(13, 17, 19, 23) && !log.maskHasBox);

        CHECK(box->fixedBackgroundPaintsInLocalCoordinates());
        CHECK(box->hasRunningAcceleratedAnimations());
        CHECK(log.paints == 2);
        auto layoutHandle = explicitServices->family<RenderBoxModelLayoutClient>();
        auto paintHandle = explicitServices->family<RenderBoxModelPaintClient>();
        CHECK(layoutHandle && paintHandle);
        CHECK(explicitServices->detachService(RenderStageKind::Paint) == RenderStageStatus::Ok);
        CHECK(!paintHandle && layoutHandle);
        // No paint service: no accelerated animation (the documented fallback), never the probe's answer.
        CHECK(!box->hasRunningAcceleratedAnimations());
        CHECK(log.paintDetached == 1 && log.paints == 2);
        CHECK(explicitServices->detachService(RenderStageKind::Layout) == RenderStageStatus::Ok);
        CHECK(!layoutHandle && log.layoutDetached == 1);
    }
    CHECK(log.paintDetached == 1 && log.layoutDetached == 1);
    {
        // A services context with no family installed: the notification entries have truthful fallbacks.
        auto bare = RenderStageServices::create();
        RenderStageRendererBinding binding(bare, *box);
        CHECK(!box->hasRunningAcceleratedAnimations());
        auto outOfFlowBefore = log.outOfFlow;
        box->removeOutOfFlowBoxesIfNeededOnStyleChange(*parentBlock, box->style(), parentBlock->style());
        CHECK(log.outOfFlow == outOfFlowBefore);
    }
    CHECK(automatic->attachRenderer(*box) == RenderStageStatus::Ok);
    CHECK(box->relativePositionOffset() == LayoutSize(17, 23));
    CHECK(!box->fixedBackgroundPaintsInLocalCoordinates());
    CHECK(!box->hasRunningAcceleratedAnimations());
    // Teardown: only the willBeDestroyed forwarding bumps `destroyed` (detach has its own counter).
    auto teardownBefore = renderBoxModelPaintCounters();
    document = nullptr;
    CHECK(page->loadHTML("<p>replacement</p>", "http://app.test/g5-b2-next"));
    page->layout();
    auto teardownAfter = renderBoxModelPaintCounters();
    CHECK(teardownAfter.destroyed > teardownBefore.destroyed);
    CHECK(teardownAfter.cleanups >= teardownBefore.cleanups + (teardownAfter.destroyed - teardownBefore.destroyed));
    std::puts("G5 B2 plumbing GREEN: positioning, border/padding/radii, paint dispatch, detach/rebind and cleanup");
}
