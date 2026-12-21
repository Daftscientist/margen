// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 C1. The integrated layout family of the native control renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the layout
// half of that renderer (RenderXLayout.cpp).

#include "config.h"

#include "RenderButton.h"
#include "RenderFileUploadControl.h"
#include "RenderListBox.h"
#include "RenderListItem.h"
#include "RenderListMarker.h"
#include "RenderMenuList.h"
#include "RenderMeter.h"
#include "RenderProgress.h"
#include "RenderScrollbarPart.h"
#include "RenderSlider.h"
#include <WebCore/NativeControlStageClients.h>

namespace WebCore {

class IntegratedNativeControlLayout final : public NativeControlLayoutClient, public RefCounted<IntegratedNativeControlLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderFileUploadControl& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderFileUploadControl& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderListBox& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderListBox& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderListItem& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderListMarker& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderMenuList& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderMenuList& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderSlider& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderSlider& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }

    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderListBox& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderMeter& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderProgress& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    void updateLogicalWidth(RenderMeter& renderer) final { renderer.updateLogicalWidthImplementation(); }

    void layout(RenderListBox& renderer) final { renderer.layoutImplementation(); }
    void layout(RenderListMarker& renderer) final { renderer.layoutImplementation(); }
    void layout(RenderScrollbarPart& renderer) final { renderer.layoutImplementation(); }
#if PLATFORM(IOS_FAMILY)
    void layout(RenderButton& renderer) final { renderer.layoutImplementation(); }
    void layout(RenderMenuList& renderer) final { renderer.layoutImplementation(); }
#endif
};

void installNativeControlLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<NativeControlLayoutClient>(adoptRef(*new IntegratedNativeControlLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
