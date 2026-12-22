// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 C2. The typed operation family for text controls (<input> text fields, <textarea>, search fields).
//
// The renderers (rendertree) keep their place in the box tree, the shadow tree they reach through the
// element, style changes, hit testing, and the scrolling that is forwarded to the inner editor. The
// sizing of the control and the layout of the inner editor, the container and the placeholder are
// boxlayout:
//
//  - TextControlLayoutClient: the content height, the average character width and the preferred content
//    width a control takes, its intrinsic widths, the layout of the children that are excluded from
//    normal layout, and the layout of the single-line text field.
//
// Text controls draw nothing themselves (their inner editor and decorations are ordinary renderers), so
// there is no paint family. The forwarding members keep the original signatures; the integrated family
// calls the private ...Implementation members. An operation without its service stops with a capability
// assertion (see ControlStageState.h).

#include "RenderBlock.h"
#include "RenderStageServices.h"

namespace WebCore {

class RenderSearchField;
class RenderTextControl;
class RenderTextControlMultiLine;
class RenderTextControlSingleLine;

class TextControlLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderTextControl&, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderTextControl&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderTextControl&) = 0;
    virtual void layoutExcludedChildren(RenderTextControl&, RelayoutChildren) = 0;
    virtual float getAverageCharWidth(RenderTextControl&) = 0;

    virtual void layoutExcludedChildren(RenderTextControlMultiLine&, RelayoutChildren) = 0;
    virtual float getAverageCharWidth(RenderTextControlMultiLine&) = 0;
    virtual LayoutUnit preferredContentLogicalWidth(const RenderTextControlMultiLine&, float charWidth) = 0;
    virtual LayoutUnit computeControlLogicalHeight(const RenderTextControlMultiLine&, LayoutUnit lineHeight, LayoutUnit nonContentHeight) = 0;

    virtual void layout(RenderTextControlSingleLine&) = 0;
    virtual float getAverageCharWidth(RenderTextControlSingleLine&) = 0;
    virtual LayoutUnit preferredContentLogicalWidth(const RenderTextControlSingleLine&, float charWidth) = 0;
    virtual LayoutUnit computeControlLogicalHeight(const RenderTextControlSingleLine&, LayoutUnit lineHeight, LayoutUnit nonContentHeight) = 0;

    virtual LayoutUnit computeControlLogicalHeight(const RenderSearchField&, LayoutUnit lineHeight, LayoutUnit nonContentHeight) = 0;
};

void installTextControlLayoutFamily(RenderStageServices&);

} // namespace WebCore
