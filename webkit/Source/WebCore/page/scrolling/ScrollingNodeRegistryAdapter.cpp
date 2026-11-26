// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ScrollingCoordinator.h"
#include "AsyncScrollingCoordinator.h"
namespace WebCore {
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
