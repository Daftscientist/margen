// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D1: renderer/layout facts copied into style as plain values. Lower contract:
// no Render*, Layout:: or page-runtime type may appear here. Every WebCore type is
// written fully qualified because namespace Style declares homonyms (Style::Color,
// Style::URL, ...) whose visibility would otherwise depend on include order.

#include <WebCore/FloatSize.h>
#include <WebCore/LayoutSize.h>
#include <WebCore/LayoutUnit.h>
#include <WebCore/PseudoElementIdentifier.h>
#include <WebCore/WritingMode.h>
#include <cstdint>
#include <optional>

namespace WebCore {
class Element;
namespace Style {
class ComputedStyle;

// Increments whenever compose completes an interleaved layout. Borrowed pointers
// in any input are valid only for the generation they were produced for.
using StyleResolutionGeneration = uint64_t;

// Stable, neutral identity of an element or one of its pseudo-elements. The element
// is borrowed: its producer must keep the actual element/host alive until the
// consumer finishes the pass. Retaining a Document alone does not retain unlinked
// elements. Result records retain their own targets separately. Never a renderer.
struct StyleElementIdentity {
    WebCore::Element* element { nullptr };
    std::optional<PseudoElementIdentifier> pseudoElementIdentifier;
    bool operator==(const StyleElementIdentity&) const = default;
};

// Document-wide viewport/environment facts. Optional sizes distinguish "no view"
// (nullopt) from a real zero-sized viewport. hasActiveRenderView mirrors today's
// document.renderView() test, which also guards viewport-unit resolution.
struct StyleViewportInputs {
    bool hasActiveRenderView { false };
    std::optional<WebCore::FloatSize> defaultViewportSize; // sizeForCSSDefaultViewportUnits
    std::optional<WebCore::FloatSize> smallViewportSize;   // sizeForCSSSmallViewportUnits
    std::optional<WebCore::FloatSize> largeViewportSize;   // sizeForCSSLargeViewportUnits
    std::optional<WebCore::FloatSize> dynamicViewportSize; // sizeForCSSDynamicViewportUnits
    std::optional<WebCore::FloatSize> layoutViewportSize;
    std::optional<WebCore::FloatSize> mediaViewportSize;
    float pageZoomFactor { 1 };
    float textZoomFactor { 1 };
    float frameScaleFactor { 1 };
    float deviceScaleFactor { 1 };
    bool printing { false };
    bool paginated { false };
    std::optional<WebCore::LayoutSize> pageSize;
    std::optional<WebCore::WritingMode> rootWritingMode;
    const ComputedStyle* rootStyle { nullptr };
    const ComputedStyle* bodyStyle { nullptr };
    // P0b (P1): the style of the initial containing block as the box tree holds it (RenderView::style() today). It can
    // differ from Document::initialContainingBlockStyle() by later adjustments, and the writing-mode propagation clones
    // it. nullptr when there is no active render view.
    const ComputedStyle* renderViewStyle { nullptr };
};

// nullopt kind means "no renderer". Geometry is separately optional: a box can
// exist before layout, and a laid-out zero-sized box is still a box.
enum class StyleBoxKind : uint8_t { Other, Box, Inline, Text, SVG };

struct StyleElementRenderFacts {
    std::optional<StyleBoxKind> kind;
    const ComputedStyle* currentStyle { nullptr };   // renderer->style() today
    const ComputedStyle* parentBoxStyle { nullptr }; // parent renderer box style
    bool isReplaced { false };
    bool isOutOfFlowPositioned { false };
    bool isInTopLayer { false };
    bool hasEligibleContainment { false };
    std::optional<WebCore::LayoutSize> staticPosition;
};

// Container query facts. hasRenderer=false and hasParent=false reproduce the
// existing "unknown" evaluation; an ineligible container is distinct from both.
struct ContainerQueryFacts {
    bool hasRenderer { false };
    bool hasParent { false };
    bool hasEligibleContainmentForSizeQuery { false };
    std::optional<WebCore::LayoutSize> contentBoxSize;            // physical
    std::optional<WebCore::LayoutUnit> contentBoxLogicalWidth;
    std::optional<WebCore::LayoutUnit> contentBoxLogicalHeight;
    std::optional<WebCore::WritingMode> writingMode;
    float absoluteZoom { 1 };
};

// nullopt referenceBoxSize keeps the existing empty-size branch of callers that
// had no renderer.
struct TransformReferenceInputs {
    std::optional<WebCore::FloatSize> referenceBoxSize;
    float zoom { 1 };
};

struct StyleResolutionInputs {
    StyleResolutionGeneration generation { 0 };
    StyleViewportInputs viewport;
    StyleElementRenderFacts element;
    const ComputedStyle* rootStyle { nullptr };
    const ComputedStyle* parentStyle { nullptr };
    const ComputedStyle* parentBoxStyle { nullptr };
};

} // namespace Style
} // namespace WebCore
