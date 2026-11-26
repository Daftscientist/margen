// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ScrollingCoordinator.h"
#include "LocalFrameView.h"
#include "AsyncScrollingCoordinator.h"
namespace WebCore {
void ScrollingCoordinator::setFrameScrollingNodeState(ScrollingNodeID arg0, const LocalFrameViewBase& arg1) { setFrameScrollingNodeState(arg0, static_cast<const LocalFrameView&>(arg1)); }
void ScrollingCoordinator::frameViewRootLayerDidChange(LocalFrameViewBase& arg0) { frameViewRootLayerDidChange(static_cast<LocalFrameView&>(arg0)); }
void ScrollingCoordinator::frameViewWillBeDetached(LocalFrameViewBase& arg0) { frameViewWillBeDetached(static_cast<LocalFrameView&>(arg0)); }
void ScrollingCoordinator::frameViewFixedObjectsDidChange(LocalFrameViewBase& arg0) { frameViewFixedObjectsDidChange(static_cast<LocalFrameView&>(arg0)); }
void ScrollingCoordinator::frameViewEventTrackingRegionsChanged(LocalFrameViewBase& arg0) { frameViewEventTrackingRegionsChanged(static_cast<LocalFrameView&>(arg0)); }
bool ScrollingCoordinator::coordinatesScrollingForFrameView(const LocalFrameViewBase& arg0) const { return coordinatesScrollingForFrameView(static_cast<const LocalFrameView&>(arg0)); }
bool ScrollingCoordinator::shouldUpdateScrollLayerPositionSynchronously(const LocalFrameViewBase& arg0) const { return shouldUpdateScrollLayerPositionSynchronously(static_cast<const LocalFrameView&>(arg0)); }
#if ENABLE(ASYNC_SCROLLING) && ENABLE(SCROLLING_THREAD)
class RegistryLayerTreeHitTestLock final : public ScrollingNodeRegistry::LayerTreeHitTestLock {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(RegistryLayerTreeHitTestLock);
public:
    explicit RegistryLayerTreeHitTestLock(ScrollingCoordinator& coordinator)
        : m_locker(&coordinator)
    {
    }
private:
    LayerTreeHitTestLocker m_locker;
};
#endif

std::unique_ptr<ScrollingNodeRegistry::LayerTreeHitTestLock> ScrollingCoordinator::lockLayersForHitTesting()
{
#if ENABLE(ASYNC_SCROLLING) && ENABLE(SCROLLING_THREAD)
    return makeUnique<RegistryLayerTreeHitTestLock>(*this);
#else
    return nullptr;
#endif
}

}
