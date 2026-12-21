// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// G5 C2. The integrated layout family of the text control renderers: each operation runs the original body,
// the private <name>Implementation member of the renderer, which is defined next to this file in the layout
// half of that renderer (RenderXLayout.cpp).

#include "config.h"

#include "RenderSearchField.h"
#include "RenderTextControl.h"
#include "RenderTextControlMultiLine.h"
#include "RenderTextControlSingleLine.h"
#include <WebCore/TextControlStageClients.h>

namespace WebCore {

class IntegratedTextControlLayout final : public TextControlLayoutClient, public RefCounted<IntegratedTextControlLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderTextControl& renderer, LayoutUnit logicalHeight, LayoutUnit logicalTop) final { return renderer.computeLogicalHeightImplementation(logicalHeight, logicalTop); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderTextControl& renderer) final { return renderer.computeIntrinsicLogicalWidthsImplementation(); }
    void computeIntrinsicLogicalWidthContributions(RenderTextControl& renderer) final { renderer.computeIntrinsicLogicalWidthContributionsImplementation(); }
    void layoutExcludedChildren(RenderTextControl& renderer, RelayoutChildren relayoutChildren) final { renderer.layoutExcludedChildrenImplementation(relayoutChildren); }
    float getAverageCharWidth(RenderTextControl& renderer) final { return renderer.getAverageCharWidthImplementation(); }

    void layoutExcludedChildren(RenderTextControlMultiLine& renderer, RelayoutChildren relayoutChildren) final { renderer.layoutExcludedChildrenImplementation(relayoutChildren); }
    float getAverageCharWidth(RenderTextControlMultiLine& renderer) final { return renderer.getAverageCharWidthImplementation(); }
    LayoutUnit preferredContentLogicalWidth(const RenderTextControlMultiLine& renderer, float charWidth) final { return renderer.preferredContentLogicalWidthImplementation(charWidth); }
    LayoutUnit computeControlLogicalHeight(const RenderTextControlMultiLine& renderer, LayoutUnit lineHeight, LayoutUnit nonContentHeight) final { return renderer.computeControlLogicalHeightImplementation(lineHeight, nonContentHeight); }

    void layout(RenderTextControlSingleLine& renderer) final { renderer.layoutImplementation(); }
    float getAverageCharWidth(RenderTextControlSingleLine& renderer) final { return renderer.getAverageCharWidthImplementation(); }
    LayoutUnit preferredContentLogicalWidth(const RenderTextControlSingleLine& renderer, float charWidth) final { return renderer.preferredContentLogicalWidthImplementation(charWidth); }
    LayoutUnit computeControlLogicalHeight(const RenderTextControlSingleLine& renderer, LayoutUnit lineHeight, LayoutUnit nonContentHeight) final { return renderer.computeControlLogicalHeightImplementation(lineHeight, nonContentHeight); }

    LayoutUnit computeControlLogicalHeight(const RenderSearchField& renderer, LayoutUnit lineHeight, LayoutUnit nonContentHeight) final { return renderer.computeControlLogicalHeightImplementation(lineHeight, nonContentHeight); }
};

void installTextControlLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<TextControlLayoutClient>(adoptRef(*new IntegratedTextControlLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
