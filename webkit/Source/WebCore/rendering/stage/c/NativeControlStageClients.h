// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 C1. Typed operation families for the native controls, the list renderers and the scrollbar parts.
//
// The renderers (rendertree) keep their place in the box tree, the state they store (the options of a
// list box, the text of a list marker, the part a scrollbar part draws), their style changes, hit testing
// and scrolling. What they used to execute inline is split by stage:
//
//  - NativeControlLayoutClient (boxlayout): intrinsic widths and heights of file upload controls, list
//    boxes, menu lists, meters, progress bars and sliders, the layout of list boxes, list markers and
//    scrollbar parts, and the iOS-only layout adjustments of buttons and menu lists.
//  - NativeControlPaintClient (paint): painting file upload controls, list boxes, list items, list markers
//    and scrollbar parts.
//
// The forwarding members in the renderers' own files keep the original signatures (they are all vtable
// slots or called from another renderer); the integrated families call the private ...Implementation
// members, the original bodies, from the layout and paint translation units. An operation without its
// service stops with a capability assertion instead of a silent default (see ControlStageState.h).
// RenderScrollbar itself has no family: it holds the parts and reaches layout and paint through them.

#include "RenderBox.h"
#include "RenderStageServices.h"

namespace WebCore {

class GraphicsContext;
class RenderButton;
class RenderFileUploadControl;
class RenderListBox;
class RenderListItem;
class RenderListMarker;
class RenderMenuList;
class RenderMeter;
class RenderProgress;
class RenderScrollbarPart;
class RenderSlider;
struct PaintInfo;

class NativeControlLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    // Intrinsic sizes (the min and max content widths of the control and its contributions).
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderFileUploadControl&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderFileUploadControl&) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderListBox&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderListBox&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderListItem&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderListMarker&) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderMenuList&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderMenuList&) = 0;
    virtual std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderSlider&) = 0;
    virtual void computeIntrinsicLogicalWidthContributions(RenderSlider&) = 0;

    // Sizes a control takes from its theme.
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderListBox&, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderMeter&, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual RenderBox::LogicalExtentComputedValues computeLogicalHeight(const RenderProgress&, LayoutUnit logicalHeight, LayoutUnit logicalTop) = 0;
    virtual void updateLogicalWidth(RenderMeter&) = 0;

    // Layout.
    virtual void layout(RenderListBox&) = 0;
    virtual void layout(RenderListMarker&) = 0;
    virtual void layout(RenderScrollbarPart&) = 0;
#if PLATFORM(IOS_FAMILY)
    virtual void layout(RenderButton&) = 0;
    virtual void layout(RenderMenuList&) = 0;
#endif
};

class NativeControlPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paintObject(RenderFileUploadControl&, PaintInfo&, const LayoutPoint& paintOffset) = 0;
    virtual void paintObject(RenderListBox&, PaintInfo&, const LayoutPoint& paintOffset) = 0;
    virtual void paint(RenderListItem&, PaintInfo&, const LayoutPoint& paintOffset) = 0;
    virtual void paint(RenderListMarker&, PaintInfo&, const LayoutPoint& paintOffset) = 0;
    virtual void paintIntoRect(RenderScrollbarPart&, GraphicsContext&, const LayoutPoint& paintOffset, const LayoutRect&) = 0;
};

// Explicit native attachment uses the same typed operation tables as integration.
void installNativeControlLayoutFamily(RenderStageServices&);
void installNativeControlPaintFamily(RenderStageServices&);

} // namespace WebCore
