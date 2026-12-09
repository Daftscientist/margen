/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2003, 2004, 2005, 2006, 2007, 2008, 2009, 2010, 2011, 2012, 2013 Apple Inc. All rights reserved.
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

#include "CSSSelector.h"
#include "ElementRuleCollector.h"
#include "InspectorCSSOMWrappers.h"
#include "MatchedDeclarationsCache.h"
#include "MediaQueryEvaluator.h"
#include "PropertyCascade.h"
#include "RuleSet.h"
#include "StyleRenderInputs.h"
#include "StyleScopeRuleSets.h"
#include "StyleResolutionSession.h"
#include <memory>
#include <wtf/HashMap.h>
#include <wtf/RefPtr.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/Vector.h>
#include <wtf/WeakPtr.h>
#include <wtf/text/AtomStringHash.h>
#include <wtf/text/StringHash.h>

namespace WebCore {

class BlendingKeyframe;
class BlendingKeyframes;
class CSSStyleSheet;
class Document;
class Element;
class RuleData;
class RuleSet;
class SelectorFilter;
class Settings;
class StyleRuleKeyframe;
class StyleProperties;
class StyleRule;
class StyleRuleKeyframes;
class StyleRulePage;
class StyleSheet;
class StyleSheetList;
class TimingFunction;
class ViewportStyleResolver;

enum class RuleMatchingBehavior: uint8_t {
    MatchAllRules,
    MatchAllRulesExcludingSMIL,
};

namespace Style {

class ComputedStyle;
class CustomFunctionRegistry;
struct BuilderContext;
struct CachedMatchResult;
struct ResolvedStyle;
struct SelectorMatchingState;
struct UnadjustedStyle;

struct ResolutionContext {
    const Style::ComputedStyle* parentStyle;
    const Style::ComputedStyle* parentBoxStyle { nullptr };
    // This needs to be provided during style resolution when up-to-date document element style is not available via DOM.
    const Style::ComputedStyle* documentElementStyle { nullptr };
    SelectorMatchingState* selectorMatchingState { nullptr };
    StyleAnchorPositionedStates* anchorPositionedStates { };

    bool isSVGUseTreeRoot { false };
};

using KeyframesRuleMap = HashMap<AtomString, Ref<StyleRuleKeyframes>>;

// G4 P1 (D1): everything the resolver family (Resolver, Adjuster, resolveDocumentStyle) reads from, or asks of, the
// box tree. Facts are copied values (never renderer pointers); the single action is the box-tree side effect the
// resolver used to perform itself. The integrated implementation lives in stylecompose/StyleResolverInputsAdapter and
// is installed by initializeG4StyleServices(). Until one is installed, and in a renderer-free cssstyle session, the
// detached services answer exactly what the old code computed when document.renderView() / element.renderer() was
// null: no box, no active view, nothing to update. Never leave the detached services in place for a living render tree.
class ResolverRenderServices {
public:
    virtual ~ResolverRenderServices() = default;

    // renderer()-derived facts of an element; kind is nullopt when it has no renderer. currentStyle is the style the
    // renderer holds (renderer->style()), borrowed until the next style or layout change.
    virtual StyleElementRenderFacts elementFacts(const Element&) const = 0;
    // The document-wide view facts. hasActiveRenderView mirrors document.renderView(); sizes are nullopt without one.
    virtual StyleViewportInputs viewportInputs(const Document&) const = 0;
    // Author style sheets changed: the box tree style of the initial containing block caches a font cascade built for
    // the previous font selector; refresh it with the document selector (a no-op without a render view).
    virtual void updateRenderViewFontCascade(const Document&) const = 0;
};

// The installed services, or the detached ones while none is installed.
WEBCORE_EXPORT const ResolverRenderServices& resolverRenderServices();
// Installs services (nullptr: back to the detached ones) and returns the previously installed ones, so a caller can
// bracket a scope with a decorator, as StyleDOMServices does for the scope invalidation factory. The installed object
// must outlive every style resolution that can run while it is installed.
WEBCORE_EXPORT const ResolverRenderServices* setResolverRenderServices(const ResolverRenderServices*);

class Resolver : public ThreadSafeRefCounted<Resolver>, public CanMakeSingleThreadWeakPtr<Resolver> {
    WTF_MAKE_TZONE_ALLOCATED(Resolver);
public:
    // Style resolvers are shared between shadow trees with identical styles. That's why we don't simply provide a Style::Scope.
    enum class ScopeType : bool { Document, ShadowTree };
    static Ref<Resolver> create(Document&, ScopeType);
    ~Resolver();

    UnadjustedStyle unadjustedStyleForElement(Element&, const ResolutionContext&, RuleMatchingBehavior = RuleMatchingBehavior::MatchAllRules);
    UnadjustedStyle unadjustedStyleForCachedMatchResult(Element&, const ResolutionContext&, CachedMatchResult&&);

    ResolvedStyle styleForElement(Element&, const ResolutionContext&, RuleMatchingBehavior = RuleMatchingBehavior::MatchAllRules);

    bool keyframeStylesForAnimation(Element&, const Style::ComputedStyle& elementStyle, const ResolutionContext&, BlendingKeyframes&, const TimingFunction*) const;

    WEBCORE_EXPORT std::optional<ResolvedStyle> styleForPseudoElement(Element&, const PseudoElementRequest&, const ResolutionContext&);

    std::unique_ptr<Style::ComputedStyle> styleForPage(int pageIndex);
    std::unique_ptr<Style::ComputedStyle> defaultStyleForElement(const Element*);

    Document& NODELETE document();
    const Document& NODELETE document() const;
    const Settings& NODELETE settings() const;

    ScopeType scopeType() const { return m_scopeType; }

    void appendAuthorStyleSheets(std::span<const Ref<CSSStyleSheet>>);

    ScopeRuleSets& ruleSets() LIFETIME_BOUND { return m_ruleSets; }
    const ScopeRuleSets& ruleSets() const LIFETIME_BOUND { return m_ruleSets; }

    const MQ::MediaQueryEvaluator& mediaQueryEvaluator() const LIFETIME_BOUND { return m_mediaQueryEvaluator; }

    void addCurrentSVGFontFaceRules();

    std::unique_ptr<Style::ComputedStyle> styleForKeyframe(Element&, const Style::ComputedStyle& elementStyle, const ResolutionContext&, const StyleRuleKeyframe&, BlendingKeyframe&) const;
    bool isAnimationNameValid(const AtomString&) const;

    void setViewTransitionStyles(CSSSelector::PseudoElement, const AtomString&, Ref<MutableStyleProperties>);

    // These methods will give back the set of rules that matched for a given element (or a pseudo-element).
    enum CSSRuleFilter {
        UAAndUserCSSRules   = 1 << 1,
        AuthorCSSRules      = 1 << 2,
        EmptyCSSRules       = 1 << 3,
        AllButEmptyCSSRules = UAAndUserCSSRules | AuthorCSSRules,
        AllCSSRules         = AllButEmptyCSSRules | EmptyCSSRules,
    };
    Vector<Ref<const StyleRule>> styleRulesForElement(const Element*, unsigned rulesToInclude = AllButEmptyCSSRules);
    Vector<Ref<const StyleRule>> pseudoStyleRulesForElement(const Element*, const std::optional<Style::PseudoElementRequest>&, unsigned rulesToInclude = AllButEmptyCSSRules);

    bool hasSelectorForId(const AtomString&) const;
    bool hasSelectorForAttribute(const Element&, const AtomString&) const;

    bool NODELETE hasViewportDependentMediaQueries() const;
    std::optional<DynamicMediaQueryEvaluationChanges> evaluateDynamicMediaQueries();

    static KeyframesRuleMap& NODELETE userAgentKeyframes();
    static void addUserAgentKeyframeStyle(Ref<StyleRuleKeyframes>&&);
    void addKeyframeStyle(Ref<StyleRuleKeyframes>&&);
    Vector<Ref<StyleRuleKeyframe>> keyframeRulesForName(const AtomString&, const TimingFunction*) const;

    const CustomFunctionRegistry* NODELETE customFunctionRegistry() const;
    CustomFunctionRegistry& ensureCustomFunctionRegistry();

    RefPtr<StyleRuleViewTransition> NODELETE viewTransitionRule() const;

    bool usesFirstLineRules() const { return m_ruleSets.features().usesFirstLineRules; }
    bool usesFirstLetterRules() const { return m_ruleSets.features().usesFirstLetterRules; }
    bool usesStartingStyleRules() const { return m_ruleSets.features().hasStartingStyleRules; }

    void invalidateMatchedDeclarationsCache();
    void clearCachedDeclarationsAffectedByViewportUnits();

    InspectorCSSOMWrappers& inspectorCSSOMWrappers() LIFETIME_BOUND { return m_inspectorCSSOMWrappers; }

    bool isSharedBetweenShadowTrees() const { return m_isSharedBetweenShadowTrees; }
    void setSharedBetweenShadowTrees() { m_isSharedBetweenShadowTrees = true; }

private:
    Resolver(Document&, ScopeType);
    void initialize();

    class State;

    State initializeStateAndStyle(const Element&, const ResolutionContext&, std::unique_ptr<Style::ComputedStyle>&& initialStyle = { });
    BuilderContext NODELETE builderContext(State&) const;

    void applyMatchedProperties(State&, const MatchResult&, PropertyCascade::IncludedProperties&&);
    void setGlobalStateAfterApplyingProperties(const BuilderState&);

    WeakPtr<Document, WeakPtrImplWithEventTargetData> m_document;
    const ScopeType m_scopeType;

    ScopeRuleSets m_ruleSets;

    KeyframesRuleMap m_keyframesRuleMap;

    std::unique_ptr<Style::CustomFunctionRegistry> m_customFunctionRegistry;

    MQ::MediaQueryEvaluator m_mediaQueryEvaluator;

    InspectorCSSOMWrappers m_inspectorCSSOMWrappers;

    MatchedDeclarationsCache m_matchedDeclarationsCache;

    bool m_matchAuthorAndUserStyles { true };
    bool m_isSharedBetweenShadowTrees { false };
};

} // namespace Style
} // namespace WebCore
