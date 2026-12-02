// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "RenderObject.h"
#include "RenderStageServices.h"
namespace WebCore {
class RenderObjectLayoutClient : public RenderStageClient {
public:
    virtual void scheduleLayout(RenderObject&, RenderElement*) = 0;
};
class RenderObjectPaintClient : public RenderStageClient {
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
// Explicit native attachment uses the same typed operation tables as integration.
void installRenderObjectLayoutFamily(RenderStageServices&);
void installRenderObjectPaintFamily(RenderStageServices&);
} // namespace WebCore
