// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// Shared by the G4 plumbing checks: decoration of a document's style services (the render facts provider and the action
// client the compose layer binds to the document's style scope). The checks feed the lower code facts the live box tree
// would never give and require the effect on the resulting style, so a lower TU that still reads the renderer (or a
// process-wide provider) ignores the decorator and the check fails.
//
// Two ways to install it: ScopedDecorator(document) decorates the services of a document that already exists; the default
// constructor decorates the services of every document whose render state is created while it is alive (compose's binding
// hook), so a check can see the first style resolution of a page it is about to load.
#pragma once

#include "AnchorPositionEvaluator.h"
#include "Document.h"
#include "Element.h"
#include "StyleComputedStyle.h"
#include "StyleDocumentScope.h"
#include "StyleScopeInvalidationAdapter.h"
#include "StyleScopeInvalidationServices.h"
#include "Styleable.h"
#include <memory>
#include <wtf/Function.h>
#include <wtf/Vector.h>
#include <wtf/WeakPtr.h>

namespace G4Test {

using namespace WebCore;

class DecoratingServices;

// What a check observes and edits. Owned by the ScopedDecorator. The decorating services of the documents it decorated refer
// to it, so the ScopedDecorator unbinds them (restores the services they decorate) before it dies.
struct DecoratorState {
    // The documents decorated through the default ScopedDecorator() and the decorating services bound to them.
    struct Decorated {
        WeakPtr<Document, WeakPtrImplWithEventTargetData> document;
        DecoratingServices* services { nullptr };
    };
    Vector<Decorated> decorated;

    // Counters of the operations the lower code asked.
    mutable unsigned elementFactsCalls { 0 };
    mutable unsigned viewportInputsCalls { 0 };
    mutable unsigned containerCalls { 0 };
    mutable unsigned boxStylesCalls { 0 };
    mutable unsigned canRender3DCalls { 0 };
    mutable unsigned anchorCalls { 0 };
    mutable unsigned fontCascadeCalls { 0 };
    mutable unsigned publishRootCalls { 0 };
    mutable unsigned applyInvalidationCalls { 0 };
    mutable unsigned requestStylePassCalls { 0 };
    // The generation each fact request carried (0 outside a resolution session, the session's generation inside one).
    mutable Vector<Style::StyleResolutionGeneration> elementGenerations;
    mutable Vector<Style::StyleResolutionGeneration> containerGenerations;
    mutable Vector<Style::StyleResolutionGeneration> viewportGenerations;
    mutable Vector<Style::StyleResolutionGeneration> anchorGenerations;
    // The generation of each element facts request, by element.
    mutable Vector<std::pair<const Element*, Style::StyleResolutionGeneration>> elementRequests;

    // Replacements of what the lower code is told.
    Function<Style::StyleElementRenderFacts(const Element&)> overrideElementFacts;
    Function<void(Style::StyleViewportInputs&)> editViewport;
    Function<void(const Element&, Style::ContainerQueryFacts&)> editContainer;
    // The same edits, told the generation of the request: a consumer of a refreshed generation sees the edited facts, one
    // that reads the document's services (generation 0) sees the live ones.
    Function<void(Style::StyleViewportInputs&, Style::StyleResolutionGeneration)> editViewportForGeneration;
    Function<void(const Element&, Style::StyleResolutionGeneration, Style::ContainerQueryFacts&)> editContainerForGeneration;
    struct BoxStyles {
        const Style::ComputedStyle* style { nullptr };
        const Style::ComputedStyle* parentStyle { nullptr };
    };
    Function<void(const Element&, BoxStyles&)> editBoxStyles;
    std::optional<WritingMode> rootWritingMode;
    std::unique_ptr<Style::ComputedStyle> renderViewStyle;
    std::optional<bool> can3D;
    std::optional<LayoutUnit> anchorShift; // added to the anchor rectangle's x of every anchor() / anchor-size() query
    bool suppressFontCascadeUpdate { false };
};

// Forwards every operation to the services it decorates, counting and editing through the shared state.
class DecoratingServices final : public Style::StyleScopeInvalidationServices {
public:
    DecoratingServices(std::unique_ptr<Style::StyleScopeInvalidationServices>&& inner, DecoratorState& state)
        : m_inner(WTF::move(inner))
        , m_state(state)
    {
    }

    Style::StyleScopeInvalidationServices& inner() { return *m_inner; }
    std::unique_ptr<Style::StyleScopeInvalidationServices> releaseInner() { return WTF::move(m_inner); }

    // Facts.
    Style::StyleElementRenderFacts elementFacts(const Styleable& styleable, Style::StyleResolutionGeneration generation) const final
    {
        ++m_state.elementFactsCalls;
        m_state.elementGenerations.append(generation);
        m_state.elementRequests.append({ &styleable.element, generation });
        if (m_state.overrideElementFacts)
            return m_state.overrideElementFacts(styleable.element);
        auto facts = m_inner->elementFacts(styleable, generation);
        if (m_state.editBoxStyles) {
            ++m_state.boxStylesCalls;
            DecoratorState::BoxStyles styles { facts.currentStyle, facts.parentBoxStyle };
            m_state.editBoxStyles(styleable.element, styles);
            facts.currentStyle = styles.style;
            facts.parentBoxStyle = styles.parentStyle;
        }
        return facts;
    }

    Style::ContainerQueryFacts containerFacts(const Element& element, Style::StyleResolutionGeneration generation) const final
    {
        ++m_state.containerCalls;
        m_state.containerGenerations.append(generation);
        auto facts = m_inner->containerFacts(element, generation);
        if (m_state.editContainer)
            m_state.editContainer(element, facts);
        if (m_state.editContainerForGeneration)
            m_state.editContainerForGeneration(element, generation, facts);
        return facts;
    }

    std::unique_ptr<Style::ComputedStyle> copyExistingStyle(const Styleable& styleable, Style::StyleResolutionGeneration generation) const final { return m_inner->copyExistingStyle(styleable, generation); }

    Style::StyleViewportInputs viewportInputs(Style::StyleResolutionGeneration generation) const final
    {
        ++m_state.viewportInputsCalls;
        m_state.viewportGenerations.append(generation);
        auto inputs = m_inner->viewportInputs(generation);
        if (m_state.rootWritingMode)
            inputs.rootWritingMode = m_state.rootWritingMode;
        if (m_state.renderViewStyle)
            inputs.renderViewStyle = m_state.renderViewStyle.get();
        if (m_state.editViewport)
            m_state.editViewport(inputs);
        if (m_state.editViewportForGeneration)
            m_state.editViewportForGeneration(inputs, generation);
        return inputs;
    }

    bool canRender3DTransforms() const final
    {
        ++m_state.canRender3DCalls;
        return m_state.can3D ? *m_state.can3D : m_inner->canRender3DTransforms();
    }

    std::unique_ptr<Style::AnchorEvaluationContext> makeAnchorEvaluationContext(Style::StyleResolutionGeneration) const final;

    // Dependency facts and scope operations: pass-through.
    Vector<Style::StyleContainerDependencySnapshot> containerDependencies(Style::StyleResolutionGeneration generation) const final { return m_inner->containerDependencies(generation); }
    Vector<Style::StyleAnchorDependencySnapshot> anchorDependencies(Style::StyleResolutionGeneration generation) const final { return m_inner->anchorDependencies(generation); }
    Vector<Style::StyleElementIdentity> positionTryDependencies(Style::StyleResolutionGeneration generation) const final { return m_inner->positionTryDependencies(generation); }
    bool hasRenderView() const final { return m_inner->hasRenderView(); }
    Style::StyleMediaQueryViewportState mediaQueryViewportState() const final { return m_inner->mediaQueryViewportState(); }
    void updateAnchorScrollAdjustments() final { m_inner->updateAnchorScrollAdjustments(); }
    Style::StyleResolutionGeneration beginGeneration() final { return m_inner->beginGeneration(); }
    void endGeneration() final { m_inner->endGeneration(); }

    // Actions.
    void applyInvalidations(std::span<const Style::StyleInvalidation> invalidations) final
    {
        ++m_state.applyInvalidationCalls;
        m_inner->applyInvalidations(invalidations);
    }
    void requestStylePass(OptionSet<Style::StyleInvalidationReason> reasons) final
    {
        ++m_state.requestStylePassCalls;
        m_inner->requestStylePass(reasons);
    }
    void publishRootStyleChanges(const Style::StyleRootStyleChanges& changes) final
    {
        ++m_state.publishRootCalls;
        m_inner->publishRootStyleChanges(changes);
    }
    void updateRenderViewFontCascade() final
    {
        ++m_state.fontCascadeCalls;
        if (!m_state.suppressFontCascadeUpdate)
            m_inner->updateRenderViewFontCascade();
    }

private:
    std::unique_ptr<Style::StyleScopeInvalidationServices> m_inner;
    DecoratorState& m_state;
};

// The live context of the decorated services, with the check's anchor shift applied to the geometry it reports.
class ShiftingAnchorContext final : public Style::AnchorEvaluationContext {
public:
    ShiftingAnchorContext(std::unique_ptr<Style::AnchorEvaluationContext>&& inner, std::optional<LayoutUnit> shift)
        : m_inner(WTF::move(inner))
        , m_shift(shift)
    {
    }
    Style::AnchorEvaluationInputs anchorInputs(const Styleable& styleable, const Element& anchor, std::optional<LogicalBoxAxis> axis) const final
    {
        auto inputs = m_inner->anchorInputs(styleable, anchor, axis);
        if (m_shift) {
            if (inputs.anchorRect)
                inputs.anchorRect->move(*m_shift, 0_lu);
            // The lower arithmetic reads the axis range of the anchor; shift it with the rectangle.
            if (axis)
                inputs.anchorRange.moveBy(*m_shift);
        }
        return inputs;
    }

private:
    std::unique_ptr<Style::AnchorEvaluationContext> m_inner;
    std::optional<LayoutUnit> m_shift;
};

inline std::unique_ptr<Style::AnchorEvaluationContext> DecoratingServices::makeAnchorEvaluationContext(Style::StyleResolutionGeneration generation) const
{
    ++m_state.anchorCalls;
    m_state.anchorGenerations.append(generation);
    return std::make_unique<ShiftingAnchorContext>(m_inner->makeAnchorEvaluationContext(generation), m_state.anchorShift);
}

inline DecoratorState*& pendingDecoratorState()
{
    static DecoratorState* state;
    return state;
}

inline std::unique_ptr<Style::StyleScopeInvalidationServices> decorateNewDocument(std::unique_ptr<Style::StyleScopeInvalidationServices>&& live, Document& document)
{
    auto* state = pendingDecoratorState();
    if (!state)
        return WTF::move(live);
    auto decorating = std::make_unique<DecoratingServices>(WTF::move(live), *state);
    state->decorated.append(DecoratorState::Decorated { WeakPtr<Document, WeakPtrImplWithEventTargetData> { document }, decorating.get() });
    return decorating;
}

// Decorates the services of one document, or of the documents created while it is alive, for the scope of one check.
class ScopedDecorator {
public:
    // Every document whose render state is created while this lives gets a decorator on its services.
    ScopedDecorator()
        : m_previousState(std::exchange(pendingDecoratorState(), &m_state))
        , m_previousDecorator(StyleCompose::setDocumentServicesDecorator(decorateNewDocument))
    {
    }

    // An existing document.
    explicit ScopedDecorator(Document& document)
        : m_scope(&Style::documentScope(document))
    {
        auto live = m_scope->exchangeServices(nullptr);
        RELEASE_ASSERT(live);
        m_scope->exchangeServices(std::make_unique<DecoratingServices>(WTF::move(live), m_state));
    }

    ~ScopedDecorator()
    {
        if (m_scope) {
            auto decorator = m_scope->exchangeServices(nullptr);
            auto* decorating = static_cast<DecoratingServices*>(decorator.get());
            m_scope->exchangeServices(decorating->releaseInner());
            return;
        }
        pendingDecoratorState() = m_previousState;
        StyleCompose::setDocumentServicesDecorator(m_previousDecorator);
        // The decorating services of the documents that outlive this object name its state: restore what they decorate. A
        // document that is gone took its services with it; one whose services were exchanged since is not ours to touch.
        for (auto& entry : m_state.decorated) {
            RefPtr document = entry.document.get();
            if (!document)
                continue;
            auto& scope = Style::documentScope(*document);
            auto current = scope.exchangeServices(nullptr);
            if (current.get() == static_cast<Style::StyleScopeInvalidationServices*>(entry.services))
                scope.exchangeServices(entry.services->releaseInner());
            else
                scope.exchangeServices(WTF::move(current));
        }
    }

    DecoratorState& get() { return m_state; }

private:
    DecoratorState m_state;
    Style::DocumentScope* m_scope { nullptr };
    DecoratorState* m_previousState { nullptr };
    StyleCompose::DocumentServicesDecorator m_previousDecorator { nullptr };
};

} // namespace G4Test
