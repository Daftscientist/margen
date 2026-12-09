// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "IntSize.h"
#include "StyleActionClient.h"
#include "StyleRenderFactsProvider.h"
#include <tuple>

namespace WebCore {
class Document;
namespace Style {
struct StyleResolutionSession;

using StyleMediaQueryViewportState = std::tuple<IntSize, float, bool>;

// The document's style services (G3 style-extension bridge, G4 P3/P11b): the render facts the style passes read, the
// actions they send back and the scope invalidation operations, for one document. Compose creates the live services
// when it creates the document's render state and binds them to the document's style scope
// (DocumentScope::exchangeServices); a document without them (renderer-free cssstyle sessions, documents before their
// render state) has the detached services below, which answer exactly what the old code computed with no render view.
// There is no process-wide registration. A session retains identities for one generation (beginGeneration to
// endGeneration); no operation forces layout.
class StyleScopeInvalidationServices : public StyleRenderFactsProvider, public StyleInvalidationClient {
public:
    virtual bool hasRenderView() const = 0;
    virtual StyleMediaQueryViewportState mediaQueryViewportState() const = 0;
    virtual void updateAnchorScrollAdjustments() = 0;
    // Brackets one consumption of the dependency lists. Identities handed out since beginGeneration stay alive until
    // endGeneration. Returns the generation to pass to the fact operations.
    virtual StyleResolutionGeneration beginGeneration() = 0;
    virtual void endGeneration() = 0;
};

// Real absence semantics for a document with no render tree: no render view, empty registries and viewport state, no
// actions. Safe for a renderer-free session; never bind it over a living render tree.
class DetachedStyleScopeInvalidationServices final : public StyleScopeInvalidationServices {
public:
    bool hasRenderView() const final { return false; }
    StyleMediaQueryViewportState mediaQueryViewportState() const final { return { }; }
    void updateAnchorScrollAdjustments() final { }
    StyleResolutionGeneration beginGeneration() final { return 0; }
    void endGeneration() final { }

    StyleElementRenderFacts elementFacts(const Styleable& styleable, StyleResolutionGeneration generation) const final { return m_facts.elementFacts(styleable, generation); }
    ContainerQueryFacts containerFacts(const WebCore::Element& element, StyleResolutionGeneration generation) const final { return m_facts.containerFacts(element, generation); }
    std::unique_ptr<ComputedStyle> copyExistingStyle(const Styleable& styleable, StyleResolutionGeneration generation) const final { return m_facts.copyExistingStyle(styleable, generation); }
    StyleViewportInputs viewportInputs(StyleResolutionGeneration generation) const final { return m_facts.viewportInputs(generation); }
    bool canRender3DTransforms() const final { return m_facts.canRender3DTransforms(); }
    std::unique_ptr<AnchorEvaluationContext> makeAnchorEvaluationContext() const final;
    Vector<StyleContainerDependencySnapshot> containerDependencies(StyleResolutionGeneration generation) const final { return m_facts.containerDependencies(generation); }
    Vector<StyleAnchorDependencySnapshot> anchorDependencies(StyleResolutionGeneration generation) const final { return m_facts.anchorDependencies(generation); }
    Vector<StyleElementIdentity> positionTryDependencies(StyleResolutionGeneration generation) const final { return m_facts.positionTryDependencies(generation); }

    void applyInvalidations(std::span<const StyleInvalidation> invalidations) final { m_client.applyInvalidations(invalidations); }
    void requestStylePass(OptionSet<StyleInvalidationReason> reasons) final { m_client.requestStylePass(reasons); }
    void publishRootStyleChanges(const StyleRootStyleChanges& changes) final { m_client.publishRootStyleChanges(changes); }
    void updateRenderViewFontCascade() final { m_client.updateRenderViewFontCascade(); }

private:
    DetachedStyleRenderFactsProvider m_facts;
    DetachedStyleInvalidationClient m_client;
};

// The services bound to the document's style scope, or the detached ones. Never null.
StyleScopeInvalidationServices& documentStyleServices(const Document&);

// The facts a style pass reads: its resolution session's when the pass runs inside one (tree resolution), otherwise the
// document's services (media query re-evaluation, sizes parsing and the other passes outside a resolution).
const StyleRenderFactsProvider& renderFactsFor(const Document&, const StyleResolutionSession*);
StyleResolutionGeneration generationFor(const StyleResolutionSession*);
// The viewport facts of the session's generation, or the document's current ones.
StyleViewportInputs viewportInputsFor(const Document&, const StyleResolutionSession*);

} // namespace Style
} // namespace WebCore
