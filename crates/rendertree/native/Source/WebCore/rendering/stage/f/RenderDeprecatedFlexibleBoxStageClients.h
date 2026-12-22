// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 F. Typed layout family for RenderDeprecatedFlexibleBox (display: -webkit-box).
//
// RenderDeprecatedFlexibleBox (rendertree) keeps the box tree, its one stored flag (whether it is
// stretching its children), the style change and the renderer name. Everything else it used to execute
// inline is layout and goes through RenderDeprecatedFlexibleBoxLayoutClient (boxlayout): the horizontal
// and vertical box layout with flexing and line clamp, intrinsic widths, and the invalidation of the
// children a line clamp had sized. It paints like any RenderBlock, so it has no paint family.
//
// The forwarding members in RenderDeprecatedFlexibleBox.cpp keep the original signatures; the integrated
// family calls the private ...Implementation members, the original bodies, from the layout translation
// unit. An operation without its service stops with a capability assertion instead of a silent default.
// clearLineClamp is the exception: a style change runs it, and where no layout service was ever
// installed no child was ever sized by a line clamp, so there is nothing to invalidate.

#include "RenderDeprecatedFlexibleBox.h"
#include "RenderStageServices.h"

namespace WebCore {

class RenderDeprecatedFlexibleBoxLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void layoutBlock(RenderDeprecatedFlexibleBox& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageHeight) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderDeprecatedFlexibleBox& renderer) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderDeprecatedFlexibleBox& renderer) = 0;
    virtual void clearLineClamp(RenderDeprecatedFlexibleBox& renderer) = 0;
};

// Explicit native attachment uses the same typed operation table as integration.
void installRenderDeprecatedFlexibleBoxLayoutFamily(RenderStageServices&);

} // namespace WebCore
