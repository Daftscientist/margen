// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 S1C. Typed operation families for the SVG text renderer (RenderSVGText).
//
// RenderSVGText (rendertree) keeps the text tree, the layout attributes and their lists, the local transform,
// bounding boxes, hit testing and positions. What it used to execute inline is split by stage:
//
//  - SVGTextLayoutClient (boxlayout): the layout of the text block (character positioning, text chunks, the
//    inline boxes and the root box), and the upkeep of the layout attributes when the subtree changes.
//  - SVGTextPaintClient (paint): painting the text block and its inline children.
//
// The forwarding members in rendering/svg/RenderSVGText.cpp keep the original signatures (vtable slots and every
// caller outside the halves); the integrated families call the private ...Implementation members, the original
// bodies, in layout/algorithms/g5/svg-res/ and paint/g5/svg-res/. An operation without its service stops with a
// capability assertion instead of a silent default.

#include "RenderStageServices.h"
#include "RenderObject.h"
#include "RenderSVGInlineText.h"
#include "RenderSVGText.h"
#include <wtf/OptionSet.h>

namespace WebCore {

struct PaintInfo;

class SVGTextLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderSVGText.
    virtual void subtreeChildWasAdded(RenderSVGText& renderer, RenderObject* child) = 0;
    virtual void subtreeChildWillBeRemoved(RenderSVGText& renderer, RenderObject* child, Vector<SVGTextLayoutAttributes*, 2>& affectedAttributes) = 0;
    virtual void subtreeChildWasRemoved(RenderSVGText& renderer, const Vector<SVGTextLayoutAttributes*, 2>& affectedAttributes) = 0;
    virtual void subtreeTextDidChange(RenderSVGText& renderer, RenderSVGInlineText* text) = 0;
    virtual void layout(RenderSVGText& renderer) = 0;
};

class SVGTextPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // RenderSVGText.
    virtual void paint(RenderSVGText& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual void paintInlineChildren(RenderSVGText& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installSVGTextLayoutFamily(RenderStageServices&);
void installSVGTextPaintFamily(RenderStageServices&);

} // namespace WebCore
