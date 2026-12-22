// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "PageRecorder.h"

#include "ContainerNodeInlines.h"
#include "Document.h"
#include "Element.h"
#include "EventTarget.h"
#include "EventTargetInterfaces.h"
#include "GraphicsContext.h"
#include "GraphicsContextStateSaver.h"
#include "IntRect.h"
#include "LayoutRect.h"
#include "LocalFrameViewBase.h"
#include "NodeDocument.h"
#include "PagePainter.h"
#include "PaintBehavior.h"
#include "RenderElement.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include "ScriptExecutionContext.h"
#include <wtf/CheckedPtr.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/RefPtr.h>
#include <wtf/Scope.h>

namespace WebCore {

namespace {

// What a target is, once looked at: the document whose frame view paints, and the element to paint alone, if the
// target is an element.
struct PaintTarget {
    RefPtr<Document> document;
    RefPtr<Element> element;
};

// A window is known here as the event target whose context is a document: the window class itself belongs to the
// page layer, which the painters do not include.
PaintTarget paintTargetFor(EventTarget& target)
{
    if (RefPtr element = dynamicDowncast<Element>(target)) {
        RefPtr document = &element->document();
        return { WTF::move(document), WTF::move(element) };
    }
    if (target.eventTargetInterface() == EventTargetInterfaceType::DOMWindow)
        return { dynamicDowncast<Document>(target.scriptExecutionContext()), nullptr };
    return { };
}

// The frame view that paints `document`, with style and layout brought up to date. Null for a document that is not
// shown in a frame: it has no render tree to paint.
LocalFrameViewBase* frameViewReadyToPaint(Document& document)
{
    CheckedPtr renderView = renderViewOf(document);
    if (!renderView)
        return nullptr;
    Ref frameView = renderView->frameView();
    frameView->updateLayoutAndStyleIfNeededRecursive();
    // Layout can replace the render tree (a new document element, a changed viewport).
    renderView = renderViewOf(document);
    return renderView ? &renderView->frameView() : nullptr;
}

// The part of the document a window shows, in the document's coordinates: the viewport at the scroll position.
IntRect windowPictureRect(LocalFrameViewBase& frameView)
{
    return frameView.visibleContentRectIncludingScrollbars();
}

// The rectangle an element's picture covers, in the document's coordinates: its box, as transformed, joined with
// the boxes of the layers under it. This is the rectangle WebKit uses for an element image
// (RenderObject::subtreePaintRootRect).
IntRect elementPictureRect(Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return { };
    LayoutRect elementBox;
    return snappedIntRect(renderer->subtreePaintRootRect(elementBox, RenderObject::RespectTransforms::Yes));
}

class RenderTreePagePainter final : public PagePainter {
public:
    std::optional<FloatSize> pictureSize(EventTarget& target) final
    {
        auto paintTarget = paintTargetFor(target);
        if (!paintTarget.document)
            return std::nullopt;
        RefPtr frameView = frameViewReadyToPaint(*paintTarget.document);
        if (!frameView)
            return std::nullopt;
        if (!paintTarget.element)
            return FloatSize { windowPictureRect(*frameView).size() };
        // After layout: an element without a renderer (display: none, or outside the document) has no picture.
        if (!paintTarget.element->renderer())
            return std::nullopt;
        return FloatSize { elementPictureRect(*paintTarget.element).size() };
    }

    void paint(EventTarget& target, GraphicsContext& context) final
    {
        auto paintTarget = paintTargetFor(target);
        if (!paintTarget.document)
            return;
        RefPtr frameView = frameViewReadyToPaint(*paintTarget.document);
        if (!frameView)
            return;

        // An element is painted alone, and its picture has no page behind it: only the element's subtree is
        // painted, as for WebKit's element image (snapshotNode in page/FrameSnapshotting.cpp). A window is painted
        // whole: the root's background and everything in the viewport.
        auto pictureRect = paintTarget.element ? elementPictureRect(*paintTarget.element) : windowPictureRect(*frameView);
        if (pictureRect.isEmpty())
            return;

        // The way WebKit paints a picture of a page (LocalFrameView::paintContentsForSnapshot): the document's
        // content in the document's coordinates. Layers that a compositor would draw on their own are painted in
        // place, images are decoded before they are drawn, and the window's own scrollbars are not part of the
        // picture: they belong to whatever shows the window. Scrollbars of boxes inside the page are content.
        auto behaviorBefore = frameView->paintBehavior();
        frameView->setPaintBehavior(behaviorBefore | PaintBehavior::FlattenCompositingLayers | PaintBehavior::Snapshotting);
        auto restoreBehavior = makeScopeExit([&] {
            frameView->setPaintBehavior(behaviorBefore);
        });

        GraphicsContextStateSaver stateSaver(context);
        context.translate(-pictureRect.x(), -pictureRect.y());
        frameView->paintContents(context, pictureRect, paintTarget.element.get(), LocalFrameViewBase::SecurityOriginPaintPolicy::AnyOrigin, nullptr);
    }
};

} // namespace

void installPageRecorder()
{
    static NeverDestroyed<RenderTreePagePainter> painter;
    installPagePainter(painter.get());
}

} // namespace WebCore
