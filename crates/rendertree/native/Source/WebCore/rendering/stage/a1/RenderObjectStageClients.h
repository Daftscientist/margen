// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "RenderObject.h"
#include "WritingMode.h"
#include "RenderStageServices.h"
namespace WebCore {
struct SelectionEndpointDirections {
    TextDirection firstLine { TextDirection::LTR };
    TextDirection lastLine { TextDirection::LTR };
    bool isSingleLine { false };
};
class RenderObjectLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
#if ASSERT_ENABLED
    virtual void didClearNeedsLayout(RenderObject&) = 0;
#endif
    virtual SelectionEndpointDirections selectionEndpointDirections(const SimpleRange&) = 0;
    virtual void makeBidiSelectionVisuallyContiguousIfNeeded(SelectionEndpointDirections, const SimpleRange&, Vector<SelectionGeometry>&) = 0;
    virtual void scheduleLayout(RenderObject&, RenderElement*) = 0;
};
class RenderObjectPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void absoluteFocusRingQuads(RenderObject&, Vector<FloatQuad>&) = 0;
    virtual RenderObject::RepaintContainerStatus containerForRepaint(const RenderObject&) = 0;
    virtual void repaintUsingContainer(const RenderObject&, SingleThreadWeakPtr<const RenderLayerModelObject>&&, const LayoutRect&, RenderObject::ClipRepaintToLayer, RenderObject::RepaintRectIsPartial) = 0;
    virtual void issueRepaint(const RenderObject&, std::optional<LayoutRect>, RenderObject::ClipRepaintToLayer, RenderObject::ForceRepaint, std::optional<LayoutBoxExtent>) = 0;
    virtual void repaint(const RenderObject&, RenderObject::ForceRepaint) = 0;
    virtual void repaintRectangle(const RenderObject&, const LayoutRect&, RenderObject::ClipRepaintToLayer, RenderObject::ForceRepaint, std::optional<LayoutBoxExtent>) = 0;
    virtual void repaintSlowRepaintObject(const RenderObject&) = 0;
    virtual void capturedInViewTransitionDidChange(RenderObject&, bool) = 0;
    virtual std::optional<PlatformLayerIdentifier> primaryLayerID(const RenderObject&) = 0;
#if ENABLE(TREE_DEBUGGING)
    virtual void showLineTree(const RenderObject&) = 0;
    virtual void outputRenderObject(const RenderObject&, TextStream&, bool, int) = 0;
    virtual void outputRenderSubTreeAndMark(const RenderObject&, TextStream&, const RenderObject*, int) = 0;
    virtual void outputRegionsInformation(const RenderObject&, TextStream&) = 0;
#endif
};
// Lifecycle observability for plumbing checks. Every layout attachment A1 creates
// is released exactly once: its detach hook is delivered once (detached), then
// the object is destroyed. At a quiescent point detached == destroyed, and
// created - destroyed is the number of renderers that still hold a box.
struct RenderObjectLayoutAttachmentCounters {
    unsigned created { 0 };
    unsigned detached { 0 };
    unsigned destroyed { 0 };
};
RenderObjectLayoutAttachmentCounters renderObjectLayoutAttachmentCounters();

// Explicit native attachment uses the same typed operation tables as integration.
void installRenderObjectLayoutFamily(RenderStageServices&);
void installRenderObjectPaintFamily(RenderStageServices&);
} // namespace WebCore
