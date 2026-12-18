// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 B3. The drawing that RenderBlock's tree half asks for while it computes selection gaps.
//
// The selection-gap geometry (RenderBlock::selectionGaps and the gap rectangles) stays with the
// tree in rendering/RenderBlock.cpp; when it is given a PaintInfo it also clips and fills. Those
// two drawing steps are defined with the rest of RenderBlock's paint half, in
// paint/g5/b3/RenderBlockPaint.cpp, so the tree half needs no graphics context.

#include "RenderBlock.h"

namespace WebCore {

// Clips each box of outOfFlowBoxes out of paintInfo's context, offset is the physical position of
// their containing block. Does nothing when outOfFlowBoxes is null.
void clipOutOutOfFlowBoxes(const PaintInfo*, const LayoutPoint& offset, TrackedRendererListHashSet* outOfFlowBoxes);

// Fills gapRect, snapped to the device pixels of block's document, with the selection background
// colour of selectionRenderer.
void fillSelectionGap(const PaintInfo&, const LayoutRect& gapRect, RenderBlock& block, RenderElement& selectionRenderer);

} // namespace WebCore
