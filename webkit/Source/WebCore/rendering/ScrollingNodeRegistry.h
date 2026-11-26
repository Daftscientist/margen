// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <memory>
#include <WebCore/ScrollingNodeLayers.h>
#include <WebCore/ScrollingCoordinatorTypes.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/FrameIdentifier.h>
#include <WebCore/LayerHostingContextIdentifier.h>
#include <WebCore/PlatformWheelEvent.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
namespace WebCore {
class LocalFrameViewBase; class RenderLayer; class ScrollableArea; class ViewportConstraints; class AbsolutePositionConstraints; struct KeyboardScroll;
class ScrollingNodeRegistry : public AbstractThreadSafeRefCountedAndCanMakeWeakPtr {
public:
    virtual ~ScrollingNodeRegistry() = default;
    class LayerTreeHitTestLock {
    public:
        virtual ~LayerTreeHitTestLock() = default;
    };
    virtual std::unique_ptr<LayerTreeHitTestLock> lockLayersForHitTesting() = 0;
    using NodeLayers = ScrollingNodeLayers;
    virtual std::optional<ScrollingNodeID> createNode(FrameIdentifier, ScrollingNodeType, ScrollingNodeID newNodeID) = 0;
    virtual std::optional<ScrollingNodeID> insertNode(FrameIdentifier, ScrollingNodeType, ScrollingNodeID newNodeID, std::optional<ScrollingNodeID> , size_t  = notFound) = 0;
    virtual void unparentNode(ScrollingNodeID) = 0;
    virtual void unparentChildrenAndDestroyNode(std::optional<ScrollingNodeID>) = 0;
    virtual void clearAllNodes(FrameIdentifier) = 0;
    virtual Vector<ScrollingNodeID> childrenOfNode(ScrollingNodeID) const = 0;
    virtual ScrollingNodeID uniqueScrollingNodeID() = 0;
    virtual void setNodeLayers(ScrollingNodeID, const NodeLayers&) = 0;
    virtual void setScrollingNodeScrollableAreaGeometry(std::optional<ScrollingNodeID>, ScrollableArea&) = 0;
    virtual void setFrameScrollingNodeState(ScrollingNodeID, const LocalFrameViewBase&) = 0;
    virtual void setViewportConstraintedNodeConstraints(ScrollingNodeID, const ViewportConstraints&) = 0;
    virtual void setPositionedNodeConstraints(ScrollingNodeID, const AbsolutePositionConstraints&) = 0;
    virtual void setRelatedOverflowScrollingNodes(ScrollingNodeID, Vector<ScrollingNodeID>&&) = 0;
    virtual void setSynchronousScrollingReasons(std::optional<ScrollingNodeID>, OptionSet<SynchronousScrollingReason>) = 0;
    virtual OptionSet<SynchronousScrollingReason> synchronousScrollingReasons(std::optional<ScrollingNodeID>) const = 0;
    virtual bool hasSynchronousScrollingReasons(std::optional<ScrollingNodeID> nodeID) const = 0;
    virtual void setLayerHostingContextIdentifierForFrameHostingNode(ScrollingNodeID, std::optional<LayerHostingContextIdentifier>) = 0;
    virtual void scrollableAreaScrollbarLayerDidChange(ScrollableArea&, ScrollbarOrientation) = 0;
    virtual void frameViewRootLayerDidChange(LocalFrameViewBase&) = 0;
    virtual void frameViewWillBeDetached(LocalFrameViewBase&) = 0;
    virtual void frameViewFixedObjectsDidChange(LocalFrameViewBase&) = 0;
    virtual void frameViewEventTrackingRegionsChanged(LocalFrameViewBase&) = 0;
    virtual bool coordinatesScrollingForFrameView(const LocalFrameViewBase&) const = 0;
    virtual bool coordinatesScrollingForOverflowLayer(const RenderLayer&) const = 0;
    virtual bool hasSubscrollers(FrameIdentifier) const = 0;
    virtual bool shouldUpdateScrollLayerPositionSynchronously(const LocalFrameViewBase&) const = 0;
    virtual bool requestScrollToPosition(ScrollableArea&, const ScrollPosition&, const ScrollPositionChangeOptions&) = 0;
    virtual bool requestStartKeyboardScrollAnimation(ScrollableArea&, const KeyboardScroll&) = 0;
    virtual bool requestStopKeyboardScrollAnimation(ScrollableArea&, bool) = 0;
    virtual void stopAnimatedScroll(ScrollableArea&) = 0;
    virtual bool isUserScrollInProgress(std::optional<ScrollingNodeID>) const = 0;
    virtual bool isRubberBandInProgress(std::optional<ScrollingNodeID>) const = 0;
    virtual bool isScrollSnapInProgress(std::optional<ScrollingNodeID>) const = 0;
    virtual WheelEventHandlingResult handleWheelEventForScrolling(const PlatformWheelEvent&, ScrollingNodeID, std::optional<WheelScrollGestureState>) = 0;
};
}
