/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2001 Dirk Mueller (mueller@kde.org)
 *           (C) 2006 Alexey Proskuryakov (ap@webkit.org)
 * Copyright (C) 2004-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2008, 2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 * Copyright (C) 2008, 2009, 2011, 2012 Google Inc. All rights reserved.
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies)
 * Copyright (C) Research In Motion Limited 2010-2011. All rights reserved.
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
 */

#include "config.h"
#include "NodeRenderStyle.h"
#include "StyleDocumentScope.h"

#include "CSSCounterStyleRegistry.h"
#include "CSSFontSelector.h"
#include "CSSKeyframesRule.h"
#include "CSSStyleSheet.h"
#include "ContainerNodeInlines.h"
#include "DocumentUpdateDriver.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementAncestorIteratorInlines.h"
#include "ElementChildIteratorInlines.h"
#include "ElementRareData.h"
#include "MatchResultCache.h"
#include "RuleSet.h"
#include "ScriptDisallowedScope.h"
#include "ShadowRoot.h"
#include "StyleDOMServices.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "PaginationValues.h"
#include "StyleCustomPropertyRegistry.h"
#include "StyleEnvironment.h"
#include "StyleInvalidator.h"
#include "StyleResolutionSession.h"
#include "StyleResolver.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleSheetContents.h"
#include "StyleStandaloneViewport.h"
#include "TypedElementDescendantIteratorInlines.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

namespace Style {

WTF_MAKE_TZONE_ALLOCATED_IMPL(DocumentScope);

DocumentScope::DocumentScope(Document& document)
    : Scope(document)
    , m_environmentServices(std::make_unique<DocumentEnvironmentStyleServices>(document))
{
}

DocumentScope::~DocumentScope() = default;

void DocumentScope::createDocumentResolver()
{
    ASSERT(!m_resolver);
    ASSERT(!m_shadowRoot);

    SetForScope isUpdatingStyleResolver { m_isUpdatingStyleResolver, true };
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;

    m_resolver = Resolver::create(m_document, Resolver::ScopeType::Document);

    if (!m_dynamicViewTransitionsStyle)
        m_dynamicViewTransitionsStyle = RuleSet::create();

    m_resolver->ruleSets().setDynamicViewTransitionsStyle(m_dynamicViewTransitionsStyle.get());

    for (auto& keyframes : m_viewTransitionKeyframes)
        m_resolver->addKeyframeStyle(keyframes.copyRef());

    protect(downcast<CSSFontSelector>(m_document->fontSelector()))->buildStarted();

    m_resolver->ruleSets().initializeUserStyle();
    m_resolver->addCurrentSVGFontFaceRules();
    m_resolver->appendAuthorStyleSheets(m_activeStyleSheets);

    protect(downcast<CSSFontSelector>(m_document->fontSelector()))->buildCompleted();
}

void DocumentScope::clearViewTransitionStyles()
{
    clearResolver();
    m_dynamicViewTransitionsStyle = nullptr;
    m_viewTransitionKeyframes.clear();
}

void DocumentScope::addViewTransitionKeyframes(Ref<StyleRuleKeyframes>&& rule)
{
    // Add to the existing resolver, if any, and retain the keyframes so they can be
    // re-established when the resolver is recreated (e.g. by a stylesheet mutation)
    // during the transition.
    if (RefPtr resolver = resolverIfExists())
        resolver->addKeyframeStyle(rule.copyRef());
    m_viewTransitionKeyframes.append(WTF::move(rule));
}

void DocumentScope::releaseMemory()
{
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;
    for (auto& descendantShadowRoot : m_document->inDocumentShadowRoots())
        const_cast<ShadowRoot&>(descendantShadowRoot).styleScope().releaseMemory();

    Scope::releaseMemory();

    m_sharedShadowTreeResolvers.clear();
    m_matchResultCache = { };
}

void DocumentScope::setPreferredStylesheetSetName(const WTF::String& name)
{
    if (m_preferredStylesheetSetName == name)
        return;
    m_preferredStylesheetSetName = name;
    didChangeActiveStyleSheetCandidates();
}

StyleScopeInvalidationServices& DocumentScope::services() const
{
    if (m_services)
        return *m_services;
    return *m_environmentServices;
}

StyleViewportInputs environmentViewportInputs(const Document& document)
{
    StyleViewportInputs inputs;
    // A document without a host has no style environment, unless it was given a standalone viewport: the neutral
    // defaults stand.
    if (auto* environment = styleEnvironmentFor(document)) {
        inputs.pageZoomFactor = environment->pageZoomFactor();
        inputs.frameScaleFactor = environment->frameScaleFactor();
        inputs.paginated = environment->viewPagination().mode != PaginationMode::Unpaginated;
    }
    // A standalone viewport stands in for the render view the viewport-percentage units measure (no render view
    // style: the initial containing block has no box to adjust its zoom).
    if (auto* standalone = documentScope(document).standaloneEnvironment(); standalone && !document.hasHost()) {
        inputs.hasActiveRenderView = true;
        inputs.defaultViewportSize = standalone->sizeForCSSDefaultViewportUnits();
        inputs.smallViewportSize = standalone->sizeForCSSSmallViewportUnits();
        inputs.largeViewportSize = standalone->sizeForCSSLargeViewportUnits();
        inputs.dynamicViewportSize = standalone->sizeForCSSDynamicViewportUnits();
    }
    inputs.deviceScaleFactor = document.deviceScaleFactor();
    inputs.printing = document.printing();
    return inputs;
}

StyleMediaQueryViewportState environmentMediaQueryViewportState(const Document& document)
{
    // A document without a view answers like the detached services; with a view it is what viewport dependent media
    // queries are evaluated against.
    auto* environment = styleEnvironmentFor(document);
    if (!hasViewport(document) || !environment)
        return { };
    return { environment->layoutSizeForMediaQueries(), environment->pageZoomFactor(), document.printing() };
}

const StandaloneStyleEnvironment* DocumentScope::standaloneEnvironment() const
{
    // Only setStandaloneViewport() gives a document without a host an environment, and it is always this one.
    if (m_document->hasHost())
        return nullptr;
    return static_cast<const StandaloneStyleEnvironment*>(m_document->styleEnvironment());
}

void DocumentScope::discardStaleRendererFreeComputedStyles()
{
    if (m_rendererFreeComputedStyleVersion == m_document->domTreeVersion())
        return;
    discardRendererFreeComputedStyles();
}

// Drops the computed style of every element of the tree and of the shadow trees in it. Element::resetComputedStyle() leaves
// out shadow trees, and elements with display: none or contents, whose style the style invalidation of a rendered document
// keeps up to date.
static void resetComputedStylesOfTree(ContainerNode& root)
{
    for (Ref element : descendantsOfType<Element>(root)) {
        element->resetComputedStyle(); // does nothing for an element without a style
        if (RefPtr shadowRoot = element->shadowRoot())
            resetComputedStylesOfTree(*shadowRoot);
    }
}

void DocumentScope::discardRendererFreeComputedStyles()
{
    // Not while a style is being resolved, which needs those of its ancestors: the rules of a shadow tree are read when the
    // first style in it needs them, and their @keyframes can change an animation that runs. The next question discards them.
    if (StyleDOMServices::singleton().updateDriver(m_document.get()).postResolutionCallbacksAreSuspended()) {
        m_rendererFreeComputedStyleVersion = std::nullopt;
        return;
    }
    m_rendererFreeComputedStyleVersion = m_document->domTreeVersion();
    ++m_rendererFreeComputedStyleGeneration;
    resetComputedStylesOfTree(m_document.get());
}

bool DocumentScope::updateRootElementUnits(const ComputedStyle& rootStyle)
{
    // Kept here and not read from the element, whose own style is dropped with the others when the document changes.
    auto previousStyle = std::exchange(m_rootElementUnitsStyle, ComputedStyle::clonePtr(rootStyle));
    if (!previousStyle)
        return false;
    if (previousStyle->fontCascadeEqual(rootStyle) && previousStyle->computedLineHeight() == rootStyle.computedLineHeight())
        return false;
    invalidateMatchedDeclarationsCache();
    return true;
}

std::unique_ptr<StyleScopeInvalidationServices> DocumentScope::exchangeServices(std::unique_ptr<StyleScopeInvalidationServices>&& services)
{
    return std::exchange(m_services, WTF::move(services));
}

StyleScopeInvalidationServices& documentStyleServices(const Document& document)
{
    return documentScope(const_cast<Document&>(document)).services();
}

const StyleRenderFactsProvider& renderFactsFor(const Document& document, const StyleResolutionSession* session)
{
    if (session)
        return session->facts;
    return documentStyleServices(document);
}

StyleResolutionGeneration generationFor(const StyleResolutionSession* session)
{
    return session ? session->generation() : 0;
}

StyleViewportInputs viewportInputsFor(const Document& document, const StyleResolutionSession* session)
{
    if (session)
        return session->inputs.viewport;
    return documentStyleServices(document).viewportInputs(0);
}

auto DocumentScope::mediaQueryViewportStateForDocument() const -> MediaQueryViewportState
{
    // These things affect evaluation of viewport dependent media queries.
    return services().mediaQueryViewportState();
}

void DocumentScope::evaluateMediaQueriesForViewportChange()
{
    auto viewportState = mediaQueryViewportStateForDocument();

    if (m_viewportStateOnPreviousMediaQueryEvaluation && *m_viewportStateOnPreviousMediaQueryEvaluation == viewportState)
        return;
    // This doesn't need to be invalidated as any changes to the rules will compute their media queries to correct values.
    m_viewportStateOnPreviousMediaQueryEvaluation = viewportState;

    evaluateMediaQueries([] (Resolver& resolver) {
        return resolver.evaluateDynamicMediaQueries();
    });
}

void DocumentScope::evaluateMediaQueriesForAccessibilitySettingsChange()
{
    evaluateMediaQueries([] (Resolver& resolver) {
        return resolver.evaluateDynamicMediaQueries();
    });
}

void DocumentScope::evaluateMediaQueriesForAppearanceChange()
{
    evaluateMediaQueries([] (Resolver& resolver) {
        return resolver.evaluateDynamicMediaQueries();
    });
}

auto DocumentScope::collectResolverScopes() -> ResolverScopes
{
    ResolverScopes resolverScopes;

    if (RefPtr resolver = resolverIfExists())
        resolverScopes.add(*resolver, Vector<WeakPtr<Scope>> { this });

    ScriptDisallowedScope::InMainThread scriptDisallowedScope;
    for (Ref shadowRoot : m_document->inDocumentShadowRoots()) {
        auto& scope = const_cast<ShadowRoot&>(shadowRoot.get()).styleScope();

        if (RefPtr resolver = scope.resolverIfExists())
            resolverScopes.add(*resolver, Vector<WeakPtr<Scope>> { }).iterator->value.append(&scope);
    }
    return resolverScopes;
}

template <typename TestFunction>
void DocumentScope::evaluateMediaQueries(TestFunction&& testFunction)
{
    auto resolverScopes = collectResolverScopes();
    for (auto& [resolver, scopes] : resolverScopes) {
        auto evaluationChanges = testFunction(resolver.get());
        if (!evaluationChanges)
            continue;

        for (auto& scope : scopes) {
            switch (evaluationChanges->type) {
            case DynamicMediaQueryEvaluationChanges::Type::InvalidateStyle: {
                Invalidator invalidator(evaluationChanges->invalidationRuleSets);
                invalidator.invalidateStyle(*scope);
                break;
            }
            case DynamicMediaQueryEvaluationChanges::Type::ResetStyle:
                scope->scheduleUpdate(UpdateType::ContentsOrInterpretation);
                break;
            }
        }
    }
}

void DocumentScope::didChangeStyleSheetEnvironment()
{
    RELEASE_ASSERT(!m_isUpdatingStyleResolver);
    RELEASE_ASSERT(!m_document->isResolvingTreeStyle());

    m_sharedShadowTreeResolvers.clear();

    ScriptDisallowedScope::InMainThread scriptDisallowedScope;
    for (auto& descendantShadowRoot : m_document->inDocumentShadowRoots())
        const_cast<ShadowRoot&>(descendantShadowRoot).styleScope().scheduleUpdate(UpdateType::ContentsOrInterpretation);

    m_document->invalidateCachedCSSParserContext();
    m_document->invalidateCachedInitialStyle();

    scheduleUpdate(UpdateType::ContentsOrInterpretation);
}

void DocumentScope::didChangeExtensionStyleSheets()
{
    // Extension stylesheets may mutate in the middle of a style update when resource loading triggers
    // content extension processing. In this case we schedule an asyncronous full stylesheet update.
    // FIXME: We should defer all resource loading after style resolution completes.
    ScriptDisallowedScope::InMainThread scriptDisallowedScope;
    for (auto& descendantShadowRoot : m_document->inDocumentShadowRoots())
        const_cast<ShadowRoot&>(descendantShadowRoot).styleScope().scheduleUpdate(UpdateType::FullForExtensionStyleSheets);

    scheduleUpdate(UpdateType::FullForExtensionStyleSheets);
}

bool DocumentScope::invalidateForLayoutDependencies(LayoutDependencyUpdateContext& context)
{
    return invalidateForLayoutDependencies(context, services());
}

namespace {
// One generation of the services' facts brackets a dependency pass: the identities it hands out stay alive for the pass only.
class GenerationScope {
public:
    explicit GenerationScope(StyleScopeInvalidationServices& services)
        : m_services(services)
    {
        m_services.beginGeneration();
    }
    ~GenerationScope() { m_services.endGeneration(); }

private:
    StyleScopeInvalidationServices& m_services;
};
}

bool DocumentScope::invalidateForLayoutDependencies(LayoutDependencyUpdateContext& context, StyleScopeInvalidationServices& services)
{
    GenerationScope generation(services);
    // Phase order is observable: containers, anchors, then position-try fallbacks.
    auto didInvalidate = false;
    didInvalidate |= invalidateForContainerDependencies(context, services);
    didInvalidate |= invalidateForAnchorDependencies(context, services);
    didInvalidate |= invalidateForPositionTryFallbacks(context, services);
    return didInvalidate;
}

bool DocumentScope::invalidateForContainerDependencies(LayoutDependencyUpdateContext& context, StyleScopeInvalidationServices& services)
{
    if (!services.hasRenderView())
        return false;

    auto previousQueryContainerDimensions = WTF::move(m_queryContainerDimensionsOnLastUpdate);
    m_queryContainerDimensionsOnLastUpdate.clear();

    Vector<CheckedPtr<Element>> containersToInvalidate;

    for (auto& container : services.containerDependencies(0)) {
        CheckedPtr containerElement = container.container.element;
        if (!containerElement)
            continue;
        auto size = container.logicalBorderBoxSize;

        auto sizeChanged = [&](LayoutSize oldSize) {
            auto& type = container.containerType;
            if (type.hasInlineSize())
                return size.width() != oldSize.width();
            if (type.hasSize())
                return size != oldSize;
            RELEASE_ASSERT_NOT_REACHED();
        };

        auto it = previousQueryContainerDimensions.find(*containerElement);
        bool changed = it == previousQueryContainerDimensions.end() || sizeChanged(it->value);
        // Protect against unstable layout by invalidating only once per container.
        if (changed && context.invalidatedContainers.add(*containerElement).isNewEntry)
            containersToInvalidate.append(containerElement);
        m_queryContainerDimensionsOnLastUpdate.add(*containerElement, size);
    }

    for (auto& toInvalidate : containersToInvalidate)
        toInvalidate->invalidateForQueryContainerSizeChange();

    return !containersToInvalidate.isEmpty();
}

bool DocumentScope::invalidateForAnchorDependencies(LayoutDependencyUpdateContext& context)
{
    GenerationScope generation(services());
    return invalidateForAnchorDependencies(context, services());
}

bool DocumentScope::invalidateForAnchorDependencies(LayoutDependencyUpdateContext& context, StyleScopeInvalidationServices& services)
{
    if (!services.hasRenderView())
        return false;

    auto previousAnchorPositions = WTF::move(m_anchorPositionsOnLastUpdate);
    m_anchorPositionsOnLastUpdate.clear();

    Vector<CheckedRef<Element>> anchoredElementsToInvalidate;

    for (auto& anchor : services.anchorDependencies(0)) {
        AnchorPosition anchorPosition { anchor.absoluteBounds, anchor.containingBlockSizes };
        m_anchorPositionsOnLastUpdate.add(anchor.identifier, anchorPosition);

        auto it = previousAnchorPositions.find(anchor.identifier);
        bool changed = it == previousAnchorPositions.end() || it->value != anchorPosition;
        if (!changed)
            continue;

        for (auto& identity : anchor.dependents) {
            RefPtr anchoredElement = identity.element;
            if (anchoredElement && identity.pseudoElementIdentifier)
                anchoredElement = anchoredElement->pseudoElementIfExists(*identity.pseudoElementIdentifier);
            if (!anchoredElement)
                continue;
            if (!context.invalidatedAnchorPositioned.add(anchoredElement.get()).isNewEntry)
                continue;
            anchoredElementsToInvalidate.append(*anchoredElement);
        }
    }

    for (auto& toInvalidate : anchoredElementsToInvalidate) {
        auto* style = toInvalidate->renderStyle();
        if (style && AnchorPositionEvaluator::isLayoutTimeAnchorPositioned(*style)) {
            StyleInvalidation invalidation { { toInvalidate.ptr(), { } }, { StyleInvalidationReason::Layout, StyleInvalidationReason::Anchor } };
            services.applyInvalidations({ &invalidation, 1 });
        }
        toInvalidate->invalidateForAnchorRectChange();
    }

    return !anchoredElementsToInvalidate.isEmpty();
}

bool DocumentScope::invalidateForPositionTryFallbacks(LayoutDependencyUpdateContext& context, StyleScopeInvalidationServices& services)
{
    if (!services.hasRenderView())
        return false;

    bool invalidated = false;

    for (auto& identity : services.positionTryDependencies(0)) {
        CheckedPtr element = identity.element;
        if (element) {
            if (!context.invalidatedAnchorPositioned.add(*element).isNewEntry)
                continue;
            element->invalidateForAnchorRectChange();
            invalidated = true;
        }
    }

    return invalidated;
}

MatchResultCache& DocumentScope::matchResultCache()
{
    if (!m_matchResultCache)
        m_matchResultCache = makeUnique<MatchResultCache>();
    return *m_matchResultCache;
}

void DocumentScope::updateAnchorPositioningStateAfterStyleResolution()
{
    services().updateAnchorScrollAdjustments(); // Is this necessary? Or will the combination of layout and scroll invalidation handle it sufficiently?

    if (m_anchorPositioningState)
        m_anchorPositioningState->removeElementsWithoutAnchors();
}

std::optional<size_t> DocumentScope::lastSuccessfulPositionOptionIndexFor(const Styleable& styleable)
{
    return m_lastSuccessfulPositionOptionIndexes.getOptional(styleable);
}

void DocumentScope::setLastSuccessfulPositionOptionIndexMap(HashMap<WeakStyleable, size_t>&& map)
{
    m_lastSuccessfulPositionOptionIndexes = WTF::move(map);
}

void DocumentScope::forgetLastSuccessfulPositionOptionIndex(const Styleable& styleable)
{
    m_lastSuccessfulPositionOptionIndexes.remove(styleable);
}

}
}
