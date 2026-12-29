/*
 * Copyright (C) 2026 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#pragma once

#include <WebCore/StyleScope.h>

namespace WebCore {

class StyleRuleKeyframes;

namespace Style {

class StandaloneStyleEnvironment;

class DocumentEnvironmentStyleServices;
class StyleScopeInvalidationServices;

// The render side's record of the anchors each anchor-positioned element resolved to. It holds render objects, so
// its type is defined above style (rendering/anchors/G4AnchorGeometry.h); the document's style scope only keeps it, so
// that it lives as long as the document's style state, as the map it replaces did.
class AnchorPositioningState {
public:
    virtual ~AnchorPositioningState() = default;
    // After a style resolution: forget the anchor-positioned elements that resolved to no anchor.
    virtual void removeElementsWithoutAnchors() = 0;
};

// Style scope for the document tree. Owns the document-level state that is shared
// by all the tree scopes (the document scope and its descendant shadow tree scopes).
// G3 D7: the document's scope also implements the document-only interface DocumentStyleSheets.
class DocumentScope final : public Scope, public DocumentStyleSheets {
    WTF_MAKE_TZONE_ALLOCATED(DocumentScope);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(DocumentScope);
    friend class Scope;
public:
    explicit DocumentScope(Document&);
    ~DocumentScope();

    void setPreferredStylesheetSetName(const WTF::String&) final;

    void releaseMemory();

    void evaluateMediaQueriesForViewportChange() final;
    void evaluateMediaQueriesForAccessibilitySettingsChange();
    void evaluateMediaQueriesForAppearanceChange() final;

    // This is called when the environment where we intrepret the stylesheets changes (for example switching to printing).
    // The change is assumed to potentially affect all author and user stylesheets including shadow roots.
    WEBCORE_EXPORT void didChangeStyleSheetEnvironment() final;

    // This is called when extension stylesheets change.
    void didChangeExtensionStyleSheets() final;

    void clearViewTransitionStyles() final;
    void addViewTransitionKeyframes(Ref<StyleRuleKeyframes>&&) final;

    MatchResultCache& matchResultCache() LIFETIME_BOUND;

    struct LayoutDependencyUpdateContext {
        WeakHashSet<const Element, WeakPtrImplWithEventTargetData> invalidatedContainers;
        WeakHashSet<const Element, WeakPtrImplWithEventTargetData> invalidatedAnchorPositioned;
    };
    bool invalidateForLayoutDependencies(LayoutDependencyUpdateContext&);
    bool invalidateForAnchorDependencies(LayoutDependencyUpdateContext&);
    bool invalidateForLayoutDependencies(LayoutDependencyUpdateContext&, StyleScopeInvalidationServices&);
    bool invalidateForAnchorDependencies(LayoutDependencyUpdateContext&, StyleScopeInvalidationServices&);

    // G4 P11b: the document's style services (render facts, actions and the dependency lists of this scope's passes).
    // Compose binds the live services when it creates the document's render state; until then, and for a document
    // without one, they are the document's environment services (no render tree, the environment facts a hosted document
    // always answered). The scope owns them, so no registry outside the document names them.
    StyleScopeInvalidationServices& services() const LIFETIME_BOUND;
    // Installs services (nullptr: back to the environment ones) and returns the previously installed ones, so a caller can
    // bracket a scope with a decorator.
    std::unique_ptr<StyleScopeInvalidationServices> exchangeServices(std::unique_ptr<StyleScopeInvalidationServices>&&);

    // The render side's anchor record (null until the render side first stores one; never for a renderer-free document).
    AnchorPositioningState* anchorPositioningState() const { return m_anchorPositioningState.get(); }
    void setAnchorPositioningState(std::unique_ptr<AnchorPositioningState>&& state) { m_anchorPositioningState = WTF::move(state); }
    void updateAnchorPositioningStateAfterStyleResolution();

    // The viewport and display settings of a document without a host (StyleStandaloneViewport.h); null until it is given
    // them, and always null for a document with a host. The document owns the environment (Document::styleEnvironment()),
    // which is how its own readers of the zoom, scale and colour scheme see it.
    const StandaloneStyleEnvironment* standaloneEnvironment() const;

    // A renderer-free document (no style composer, so no render tree) gets no style invalidation when its tree changes:
    // the computed styles cached on its elements are dropped before a computed style is read if the tree changed since
    // they were resolved (any change to an element, attribute or text, including style sheet text), or at once.
    void discardStaleRendererFreeComputedStyles();
    void discardRendererFreeComputedStyles();
    // How many times they were dropped: DOMStyleLayer::computedStyleGeneration().
    uint64_t rendererFreeComputedStyleGeneration() const { return m_rendererFreeComputedStyleGeneration; }
    // Takes the new style of the root element, resolved without a style composer. When its font or its line height changed,
    // which rem, rlh and the others refer to, the cached results that used them go, and it returns true.
    bool updateRootElementUnits(const ComputedStyle&);

    std::optional<size_t> lastSuccessfulPositionOptionIndexFor(const Styleable&);
    void setLastSuccessfulPositionOptionIndexMap(HashMap<WeakStyleable, size_t>&&);
    void forgetLastSuccessfulPositionOptionIndex(const Styleable&);

private:
    void createDocumentResolver();

    using ResolverScopes = HashMap<Ref<Resolver>, Vector<WeakPtr<Scope>>>;
    ResolverScopes collectResolverScopes();
    template <typename TestFunction> void evaluateMediaQueries(TestFunction&&);

    using MediaQueryViewportState = std::tuple<IntSize, float, bool>;
    MediaQueryViewportState mediaQueryViewportStateForDocument() const;

    bool invalidateForContainerDependencies(LayoutDependencyUpdateContext&, StyleScopeInvalidationServices&);
    bool invalidateForPositionTryFallbacks(LayoutDependencyUpdateContext&, StyleScopeInvalidationServices&);

    WTF::String m_preferredStylesheetSetName;
    std::unique_ptr<StyleScopeInvalidationServices> m_services;
    std::unique_ptr<DocumentEnvironmentStyleServices> m_environmentServices;
    // The tree version the renderer-free computed styles were resolved at.
    std::optional<uint64_t> m_rendererFreeComputedStyleVersion;
    uint64_t m_rendererFreeComputedStyleGeneration { 0 };
    std::unique_ptr<ComputedStyle> m_rootElementUnitsStyle; // the root's style when updateRootElementUnits() last ran

    RefPtr<RuleSet> m_dynamicViewTransitionsStyle;
    Vector<Ref<StyleRuleKeyframes>> m_viewTransitionKeyframes;

    // Geometry snapshots survive resolver/stylesheet cache replacement. They are
    // refreshed only by their corresponding viewport/layout evaluation.
    std::optional<MediaQueryViewportState> m_viewportStateOnPreviousMediaQueryEvaluation;
    WeakHashMap<Element, LayoutSize, WeakPtrImplWithEventTargetData> m_queryContainerDimensionsOnLastUpdate;

    struct AnchorPosition {
        LayoutRect absoluteRect;
        Vector<LayoutSize, 2> containingBlockSizes;

        bool operator==(const AnchorPosition&) const = default;
    };
    // Opaque per-box identifiers; render weak keys and geometry production live above.
    HashMap<uint64_t, AnchorPosition> m_anchorPositionsOnLastUpdate;
    // Stores the last successful position option for each anchor-positioned element.
    // This is recorded when ResizeObserver events are delivered, at Document::updateResizeObservations
    HashMap<WeakStyleable, size_t> m_lastSuccessfulPositionOptionIndexes;

    std::unique_ptr<MatchResultCache> m_matchResultCache;

    HashMap<ResolverSharingKey, Ref<Resolver>> m_sharedShadowTreeResolvers;

    std::unique_ptr<AnchorPositioningState> m_anchorPositioningState;
};

// G3 Z2 (Z36): the style scope of a document (created on first use). Was Document::styleScope(), declared in dom/Document.h and defined in the
// style layer.
DocumentScope& documentScope(Document&);
const DocumentScope& documentScope(const Document&);

}
}

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::Style::DocumentScope)
    static bool isType(const WebCore::Style::Scope& scope) { return !scope.shadowRoot(); }
SPECIALIZE_TYPE_TRAITS_END()
