// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D2: pure abstract, non-owning per-session provider of copied render facts.
// Requests never force layout; compose completes layout, bumps the generation and
// refreshes facts before calling style again. Concrete integrated providers live in
// rendering/style-inputs/ and stylecompose/ (P1-P11); none may be constructed here.

#include "StyleRenderInputs.h"
#include <WebCore/ScopedName.h>
#include <WebCore/LayoutRect.h>
#include "StyleContainerType.h"
#include <memory>
#include <wtf/Vector.h>

namespace WebCore {
struct Styleable;
namespace Style {
class AnchorEvaluationContext;

// Invalidation geometry is separate from ContainerQueryFacts: queries consume
// content-box dimensions, while dependency invalidation compares logical border
// boxes. container is the box's element/pseudo identity; use its host element
// (container.element) as the invalidation/deduplication key, including for pseudos.
// containerType is the box's own style's container-type (renderer->style() today,
// which for a ::before/::after box is the pseudo's style, not the host's). It selects
// the comparison exactly as before: inline-size compares width only, size compares
// both dimensions. Providers list only boxes registered as size containers.
struct StyleContainerDependencySnapshot {
    StyleElementIdentity container;
    WebCore::LayoutSize logicalBorderBoxSize;
    ContainerType containerType;
};

// Neutral key for one registered anchor box. The provider assigns a nonzero,
// document-unique value, stable across generations for that box's lifetime and
// replaced when its box is reconstructed. It is not a castable renderer pointer.
// P3 keys previous geometry by this id, matching the old weak box-keyed map.
using StyleAnchorDependencyIdentifier = uint64_t;

// Snapshot of one registered anchor and its associated element/pseudo identity.
// containingBlockSizes contains content-box sizes, nearest to outermost, of
// EVERY ancestor containing block that can contain absolutely positioned objects.
// An empty chain is valid. Compare absoluteBounds AND the complete ordered chain.
struct StyleAnchorDependencySnapshot {
    StyleAnchorDependencyIdentifier identifier { 0 };
    // element may be null for an anonymous registered box; identifier still keys
    // its geometry and dependents. Do not drop that box's dependency snapshot.
    StyleElementIdentity anchor;
    WebCore::LayoutRect absoluteBounds;
    Vector<WebCore::LayoutSize, 2> containingBlockSizes;
    // The reverse anchor-positioned-to-anchor mapping for this anchor, preserving
    // registry order. Each identity selects its real element, or the existing
    // pseudo element on identity.element when a pseudo identifier is present.
    // Omit dead/missing elements and missing pseudos; do not create a pseudo.
    // P3 invalidates/deduplicates those selected elements, not the pseudo's host.
    Vector<StyleElementIdentity> dependents;
};

// The dependency-only part of D2, usable by invalidation without query geometry.
class StyleDependencyFactsProvider {
public:
    virtual ~StyleDependencyFactsProvider() = default;
    // Copied registries in their existing iteration order, coherent for generation.
    // No render view means empty vectors. Container entries require a live
    // element/host, as in the old container loop; anchor entries require a live
    // registered box, even if it is anonymous. A real zero size/empty rectangle
    // is PRESENT, never an absence sentinel.
    // These calls never force layout. Compose refreshes them after layout and
    // keeps every borrowed identity alive through the pass's consumption.
    virtual Vector<StyleContainerDependencySnapshot> containerDependencies(StyleResolutionGeneration) const = 0;
    virtual Vector<StyleAnchorDependencySnapshot> anchorDependencies(StyleResolutionGeneration) const = 0;
    // Only candidates overflowing their inset-modified containing block; their
    // identities use the pseudo host as the deduplication key, as in the old loop.
    virtual Vector<StyleElementIdentity> positionTryDependencies(StyleResolutionGeneration) const = 0;
};

class StyleRenderFactsProvider : public StyleDependencyFactsProvider {
public:
    virtual ~StyleRenderFactsProvider() = default;
    virtual StyleElementRenderFacts elementFacts(const Styleable&, StyleResolutionGeneration) const = 0;
    virtual ContainerQueryFacts containerFacts(const WebCore::Element&, StyleResolutionGeneration) const = 0;
    // A copy of the style currently applied to the element's box (renderer->style()
    // today); nullptr when there is no box. Never forces style or layout.
    virtual std::unique_ptr<ComputedStyle> copyExistingStyle(const Styleable&, StyleResolutionGeneration) const = 0;
    // P11b: the document-wide view facts of a generation (the four viewport sizes, zoom/scale/printing/pagination, the
    // root writing mode and the initial containing block's box style). hasActiveRenderView mirrors document.renderView().
    // Borrowed style pointers inside are valid until the next style or layout change, i.e. for the generation.
    virtual StyleViewportInputs viewportInputs(StyleResolutionGeneration) const = 0;
    // media transform-3d: whether the view's compositor can render 3D transforms. Asked only when that feature is evaluated
    // (the compositor is created on first use).
    virtual bool canRender3DTransforms() const = 0;
    // The synchronous geometry behind one anchor() / anchor-size() evaluation in a length: a new context for each query, so a
    // second lookup never reuses a rectangle. The lower evaluator supplies the semantics. Carries the generation of the
    // pass that asks (0 outside a resolution session).
    virtual std::unique_ptr<AnchorEvaluationContext> makeAnchorEvaluationContext(StyleResolutionGeneration) const = 0;
};

// Real absence semantics for a document without a render tree (detached documents,
// renderer-free cssstyle sessions). Each answer is exactly what today's code computes
// when document.renderView() / element.renderer() is null: no box kind, unknown
// container (hasRenderer=false), unresolved anchors, no existing box style and no
// registered container/anchor/position-try boxes. Never install this for a living
// render tree: the integrated engine always supplies its real provider.
class DetachedStyleRenderFactsProvider final : public StyleRenderFactsProvider {
public:
    StyleElementRenderFacts elementFacts(const Styleable&, StyleResolutionGeneration) const final { return { }; }
    ContainerQueryFacts containerFacts(const WebCore::Element&, StyleResolutionGeneration) const final { return { }; }
    std::unique_ptr<ComputedStyle> copyExistingStyle(const Styleable&, StyleResolutionGeneration) const final { return nullptr; }
    Vector<StyleContainerDependencySnapshot> containerDependencies(StyleResolutionGeneration) const final { return { }; }
    Vector<StyleAnchorDependencySnapshot> anchorDependencies(StyleResolutionGeneration) const final { return { }; }
    Vector<StyleElementIdentity> positionTryDependencies(StyleResolutionGeneration) const final { return { }; }
    StyleViewportInputs viewportInputs(StyleResolutionGeneration) const final { return { }; }
    bool canRender3DTransforms() const final { return false; }
    // Defined with the lower anchor evaluator's absent-geometry context (StyleResolutionContexts.cpp).
    std::unique_ptr<AnchorEvaluationContext> makeAnchorEvaluationContext(StyleResolutionGeneration) const final;
};

} // namespace Style
} // namespace WebCore
