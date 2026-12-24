// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 S1A and S2A. The integrated layout family of the SVG geometry renderers: each operation runs the original
// body, the private <name>Implementation member of the renderer, which is defined next to this file in the layout
// half of that renderer (RenderSVG...Layout.cpp).

#include "config.h"

#include "LegacyRenderSVGContainer.h"
#include "LegacyRenderSVGForeignObject.h"
#include "LegacyRenderSVGHiddenContainer.h"
#include "LegacyRenderSVGImage.h"
#include "LegacyRenderSVGRoot.h"
#include "LegacyRenderSVGShape.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "RenderSVGContainer.h"
#include "RenderSVGForeignObject.h"
#include "RenderSVGHiddenContainer.h"
#include "RenderSVGImage.h"
#include "RenderSVGRoot.h"
#include "RenderSVGShape.h"
#include "RenderSVGViewportContainer.h"
#include <WebCore/SvgGeometryStageClients.h>

namespace WebCore {

class IntegratedSvgGeometryLayout final : public SvgGeometryLayoutClient, public RefCounted<IntegratedSvgGeometryLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void layout(RenderSVGContainer& renderer) final { renderer.layoutImplementation(); }
    void layoutChildren(RenderSVGContainer& renderer) final { renderer.layoutChildrenImplementation(); }

    void updateLogicalWidth(RenderSVGForeignObject& renderer) final { renderer.updateLogicalWidthImplementation(); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderSVGForeignObject& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    void layout(RenderSVGForeignObject& renderer) final { renderer.layoutImplementation(); }

    void layout(RenderSVGHiddenContainer& renderer) final { renderer.layoutImplementation(); }

    void layout(RenderSVGImage& renderer) final { renderer.layoutImplementation(); }
    bool updateImageViewport(RenderSVGImage& renderer) final { return renderer.updateImageViewportImplementation(); }

    LayoutUnit computeReplacedLogicalWidth(const RenderSVGRoot& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) final { return renderer.computeReplacedLogicalWidthImplementation(isComputingIntrinsicSize); }
    LayoutUnit computeReplacedLogicalHeight(const RenderSVGRoot& renderer, std::optional<LayoutUnit> estimatedUsedWidth) final { return renderer.computeReplacedLogicalHeightImplementation(estimatedUsedWidth); }
    void layout(RenderSVGRoot& renderer) final { renderer.layoutImplementation(); }

    void layout(RenderSVGShape& renderer) final { renderer.layoutImplementation(); }

    bool updateLayoutSizeIfNeeded(RenderSVGViewportContainer& renderer) final { return renderer.updateLayoutSizeIfNeededImplementation(); }

    void layout(LegacyRenderSVGContainer& renderer) final { renderer.layoutImplementation(); }

    void updateLogicalWidth(LegacyRenderSVGForeignObject& renderer) final { renderer.updateLogicalWidthImplementation(); }
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const LegacyRenderSVGForeignObject& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    void layout(LegacyRenderSVGForeignObject& renderer) final { renderer.layoutImplementation(); }

    void layout(LegacyRenderSVGHiddenContainer& renderer) final { renderer.layoutImplementation(); }

    void layout(LegacyRenderSVGImage& renderer) final { renderer.layoutImplementation(); }
    bool updateImageViewport(LegacyRenderSVGImage& renderer) final { return renderer.updateImageViewportImplementation(); }

    LayoutUnit computeReplacedLogicalWidth(const LegacyRenderSVGRoot& renderer, IsComputingIntrinsicSize isComputingIntrinsicSize) final { return renderer.computeReplacedLogicalWidthImplementation(isComputingIntrinsicSize); }
    LayoutUnit computeReplacedLogicalHeight(const LegacyRenderSVGRoot& renderer, std::optional<LayoutUnit> estimatedUsedWidth) final { return renderer.computeReplacedLogicalHeightImplementation(estimatedUsedWidth); }
    void layout(LegacyRenderSVGRoot& renderer) final { renderer.layoutImplementation(); }

    void layout(LegacyRenderSVGShape& renderer) final { renderer.layoutImplementation(); }

    void determineIfLayoutSizeChanged(LegacyRenderSVGViewportContainer& renderer) final { renderer.determineIfLayoutSizeChangedImplementation(); }
    void calcViewport(LegacyRenderSVGViewportContainer& renderer) final { renderer.calcViewportImplementation(); }
};

void installSvgGeometryLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<SvgGeometryLayoutClient>(adoptRef(*new IntegratedSvgGeometryLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
