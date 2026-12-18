// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/FormattingContext.h>
#include <WebCore/FormattingConstraints.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {
namespace Layout {

struct InlineLayoutResult;

// What an inline formatting context produced, kept by the LayoutState for its root: the lines and display boxes, and the
// gaps that clearance left before the first and after the last line.
struct InlineContentLayout {
    WTF_MAKE_STRUCT_TZONE_ALLOCATED(InlineContentLayout);

    InlineContentLayout();
    ~InlineContentLayout();

    std::unique_ptr<InlineLayoutResult> result;
    float clearGapBeforeFirstLine { 0 };
    float clearGapAfterLastLine { 0 };
};

// Runs an inline formatting context where the layout core expects a FormattingContext.
//
// The block formatting context lays out a block container whose in-flow children are inline-level (an inline formatting
// context root) by asking LayoutContext::createFormattingContext for that root's formatting context, and later asks the
// same for its content height and intrinsic widths. In the engine, that work is done by the render tree integration
// (LayoutIntegration::LineLayout, driven by RenderBlockFlow); this adapter does it from the layout tree alone:
//
// - it sizes the inline-level boxes the line builder reads (inline boxes' margins, borders and padding; floats and
//   atomic inline boxes such as inline-blocks are laid out through their own formatting context when the line builder
//   reaches them, see layoutBoxWithOwnFormattingContext),
// - it gives the inline formatting context the floats that intrude from the enclosing block formatting context, in the
//   root's coordinates, and hands the floats the lines placed back to it,
// - it runs InlineFormattingContext::layout and keeps the result in the LayoutState (LayoutState::inlineContentLayout).
class InlineFormattingContextAdapter final : public FormattingContext {
    WTF_MAKE_TZONE_ALLOCATED(InlineFormattingContextAdapter);
public:
    InlineFormattingContextAdapter(const ElementBox& formattingContextRoot, LayoutState&);

    void layoutInFlowContent(const ConstraintsForInFlowContent&) override;
    IntrinsicWidthConstraints computedIntrinsicWidthConstraints() override;
    // The distance from the top of the first line to the bottom of the last line with in-flow content, plus clearance
    // gaps; for a root that also establishes a block formatting context, extended to the bottom of its floats.
    LayoutUnit usedContentHeight() const override;

    // Whether the laid-out content has no line with content, so that the root's margins may collapse through it.
    // Before the root is laid out, whether it has any content that could make a line.
    static bool isEmptyForMarginCollapsing(const ElementBox& formattingContextRoot, const LayoutState&);

    // Lays out a float or an atomic inline-level box (inline-block, inline replaced) of an inline formatting context:
    // border, padding, width and horizontal margins against its containing block, its content through its own
    // formatting context, then height and vertical margins. Its position is the line builder's (or the float
    // placement's) to set.
    static void layoutBoxWithOwnFormattingContext(const ElementBox&, LayoutState&);

private:
    enum class GeometryMode : uint8_t { Layout, MinimumContent, MaximumContent };
    void updateInlineLevelBoxGeometries(LayoutUnit availableWidth, GeometryMode);
};

}
}

SPECIALIZE_TYPE_TRAITS_LAYOUT_FORMATTING_CONTEXT(InlineFormattingContextAdapter, isInlineFormattingContext())
