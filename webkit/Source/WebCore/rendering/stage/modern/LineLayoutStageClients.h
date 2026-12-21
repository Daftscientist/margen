// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 modern (L3). Typed layout family for LayoutIntegration::LineLayout, the lines of one block.
//
// LineLayout's tree half (layout/integration/inline/LayoutIntegrationLineLayout.cpp, rendertree) keeps
// what is read after a layout: finding the lines a renderer is in, the line and box iterators, line
// counts, baselines, the rectangles of inline boxes and hit testing. All of it reads the published
// line model (LayoutIntegration::InlineContent). Building and laying out the lines, keeping them up to
// date after tree and style changes, pagination and overflow are layout
// (layout/algorithms/g5/modern/LineLayoutLayout.cpp, boxlayout); drawing is paint
// (paint/g5/modern/LayoutIntegrationLineLayoutPaint.cpp).
//
// Most layout members are called only by layout code and keep their names. The eight below are also
// called by tree code (RenderBlockFlow, RenderInline, RenderButton, the render tree builder), so they
// stay in the tree half as forwarders with their original signatures and reach their bodies, the
// private ...Implementation members, through this family.
//
// An operation without its service stops with a capability assertion instead of a silent default: a
// LineLayout exists only once a layout built it, and from then on layout keeps state in it. The one
// exception is updateStyle, which takes a renderer, not a LineLayout, and is run by style changes on
// trees that may have no layout engine: where no layout service was ever installed the renderer has no
// layout box whose style could be stale, so there is nothing to update.

#include "LayoutIntegrationLineLayout.h"
#include "RenderStageServices.h"

namespace WebCore {

class LineLayoutLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // Whether the renderer has a box with geometry in the formatting context of these lines.
    virtual bool contains(const LayoutIntegration::LineLayout& lineLayout, const RenderElement& renderer) = 0;
    // The border box of an inline box, from the box geometry layout computed for it.
    virtual LayoutRect enclosingBorderBoxRectFor(const LayoutIntegration::LineLayout& lineLayout, const RenderInline& renderer) = 0;

    // Copies the renderer's current style to its layout box.
    virtual void updateStyle(const RenderObject& renderer) = 0;
    // Record what a coming style change damages. They return whether the lines can be repaired in place.
    virtual bool rootStyleWillChange(LayoutIntegration::LineLayout& lineLayout, const RenderBlockFlow& root, const Style::ComputedStyle& newStyle) = 0;
    virtual bool styleWillChange(LayoutIntegration::LineLayout& lineLayout, const RenderElement& renderer, const Style::ComputedStyle& newStyle, Style::Difference diff) = 0;

    // Tree mutations. shouldInvalidateLineLayoutAfterTreeMutation says whether the lines must be dropped;
    // if not, insertedIntoTree and removedFromTree update the layout boxes and record the damage. They
    // return whether the lines can be repaired in place.
    virtual bool shouldInvalidateLineLayoutAfterTreeMutation(const RenderBlockFlow& parent, const RenderObject& renderer, const LayoutIntegration::LineLayout& lineLayout, bool isRemoval) = 0;
    virtual bool insertedIntoTree(LayoutIntegration::LineLayout& lineLayout, const RenderElement& parent, RenderObject& child) = 0;
    virtual bool removedFromTree(LayoutIntegration::LineLayout& lineLayout, const RenderElement& parent, RenderObject& child) = 0;
};

// Explicit native attachment uses the same typed operation table as integration.
void installLineLayoutLayoutFamily(RenderStageServices&);

} // namespace WebCore
