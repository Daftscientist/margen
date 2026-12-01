// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D2: pure abstract, non-owning per-session provider of copied render facts.
// Requests never force layout; compose completes layout, bumps the generation and
// refreshes facts before calling style again. Concrete integrated providers live in
// rendering/style-inputs/ and stylecompose/ (P1-P11); none may be constructed here.

#include "StyleAnchorInputs.h"
#include "StyleRenderInputs.h"
#include <memory>
#include <wtf/Vector.h>

namespace WebCore {
struct Styleable;
namespace Style {

class StyleRenderFactsProvider {
public:
    virtual ~StyleRenderFactsProvider() = default;
    virtual StyleElementRenderFacts elementFacts(const Styleable&, StyleResolutionGeneration) const = 0;
    virtual ContainerQueryFacts containerFacts(const WebCore::Element&, StyleResolutionGeneration) const = 0;
    virtual StyleAnchorInputs anchorFacts(const Styleable&, const std::optional<ScopedName>&, StyleResolutionGeneration) const = 0;
    // A copy of the style currently applied to the element's box (renderer->style()
    // today); nullptr when there is no box. Never forces style or layout.
    virtual std::unique_ptr<ComputedStyle> copyExistingStyle(const Styleable&, StyleResolutionGeneration) const = 0;
    // Identity lists replacing RenderView's containerQueryBoxes/anchors/positionTryBoxes walks.
    virtual Vector<StyleElementIdentity> containerDependencies(StyleResolutionGeneration) const = 0;
    virtual Vector<StyleElementIdentity> anchorDependencies(StyleResolutionGeneration) const = 0;
    virtual Vector<StyleElementIdentity> positionTryDependencies(StyleResolutionGeneration) const = 0;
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
    StyleAnchorInputs anchorFacts(const Styleable&, const std::optional<ScopedName>& name, StyleResolutionGeneration) const final
    {
        StyleAnchorInputs inputs;
        inputs.name = name;
        return inputs;
    }
    std::unique_ptr<ComputedStyle> copyExistingStyle(const Styleable&, StyleResolutionGeneration) const final { return nullptr; }
    Vector<StyleElementIdentity> containerDependencies(StyleResolutionGeneration) const final { return { }; }
    Vector<StyleElementIdentity> anchorDependencies(StyleResolutionGeneration) const final { return { }; }
    Vector<StyleElementIdentity> positionTryDependencies(StyleResolutionGeneration) const final { return { }; }
};

} // namespace Style
} // namespace WebCore
