// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 I1. The renderers retain their text, styles, line lists and geometry.
// Layout measures text and constructs lines. Paint consumes the published
// lines and the metrics of combined text. Both families share one lookup
// per context, including for SVG line boxes owned by a text renderer.

#include "RenderStageServices.h"
#include "RenderText.h"

namespace WebCore {

class LegacyInlineFlowBox;
class RenderCombineText;
class RenderInline;
struct PaintInfo;

class InlineRendererLayoutClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void initiateFontLoadingByAccessingGlyphDataAndComputeCanUseSimplifiedTextMeasuring(RenderText& renderer, const String& textContent) = 0;
    virtual float hangablePunctuationStartWidth(const RenderText& renderer, unsigned index) = 0;
    virtual float hangablePunctuationEndWidth(const RenderText& renderer, unsigned index) = 0;
    virtual unsigned firstCharacterIndexStrippingSpaces(const RenderText& renderer) = 0;
    virtual unsigned lastCharacterIndexStrippingSpaces(const RenderText& renderer) = 0;
    virtual RenderText::Widths trimmedIntrinsicLogicalWidths(RenderText& renderer, float leadingWidth, bool& stripFrontSpaces) = 0;
    virtual float minLogicalWidth(const RenderText& renderer) = 0;
    virtual float maxLogicalWidth(const RenderText& renderer) = 0;
    virtual void computeMinMaxIntrinsicLogicalWidths(RenderText& renderer, float leadingWidth, bool forcedMinMaxWidthComputation) = 0;
    virtual float width(const RenderText& renderer, unsigned from, unsigned len, float xPos, bool firstLine, SingleThreadWeakHashSet<const Font>* fallbackFonts, GlyphOverflow* glyphOverflow) = 0;
    virtual float width(const RenderText& renderer, unsigned from, unsigned length, const FontCascade& fontCascade, float xPos, SingleThreadWeakHashSet<const Font>* fallbackFonts, GlyphOverflow* glyphOverflow) = 0;
    virtual bool mayAffectLayout(const RenderInline& renderer) = 0;
    virtual RenderObject::RepaintRects computeVisibleRectsUsingPaintOffset(const RenderInline& renderer, const RenderObject::RepaintRects& rects) = 0;
    virtual std::unique_ptr<LegacyInlineFlowBox> createInlineFlowBox(RenderInline& renderer) = 0;
    virtual LegacyInlineFlowBox* createAndAppendInlineFlowBox(RenderInline& renderer) = 0;
    // Does the layout work that text owes because it was attached or edited while its tree had no
    // layout engine: the glyph measurement of its first style and the fit of combined text. Layout
    // calls this before it first reads the text; it does nothing for text that owes nothing.
    virtual void resolvePendingTextLayoutWork(const RenderText& renderer) = 0;
    virtual LegacyInlineTextBox* createAndAppendLineBox(RenderTextLineBoxes& boxes, RenderSVGInlineText& renderText) = 0;
    virtual LayoutSize cachedPaintOffset(const RenderInline& renderer) = 0;
    virtual void updateLineStyle(RenderText& renderer) = 0;
    virtual void invalidateLineLayout(RenderText& renderer) = 0;
    virtual void updateTextContent(RenderText& renderer, std::optional<size_t> offset, size_t oldLength) = 0;
};

class InlineRendererPaintClient : public RenderStageClient, public RenderStageFamilyLifecycle {
public:
    virtual void paint(RenderInline& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) = 0;
    virtual std::optional<FloatPoint> computeTextOrigin(const RenderCombineText& renderer, const FloatRect& boxRect) = 0;
};

void installInlineRendererLayoutFamily(RenderStageServices&);
void installInlineRendererPaintFamily(RenderStageServices&);

} // namespace WebCore
