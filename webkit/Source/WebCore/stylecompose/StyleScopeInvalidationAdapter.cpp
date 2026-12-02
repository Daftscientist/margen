// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleScopeInvalidationAdapter.h"

#include "AnchorPositionEvaluator.h"
#include "ContainerNodeInlines.h"
#include "Element.h"
#include "LocalFrameViewBase.h"
#include "PseudoElement.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleDOMServices.h"
#include "StyleDocumentScope.h"
#include "StyleEnvironment.h"
#include "StyleRelations.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleUpdate.h"
#include "StyleableInlines.h"
#include <limits>
#include <wtf/Function.h>
#include <wtf/NeverDestroyed.h>

namespace WebCore::StyleCompose {

using namespace Style;

namespace {

StyleAnchorDependencyIdentifier identifierForAnchor(const RenderBoxModelObject& box)
{
    // Weak keys distinguish reconstruction even when the allocator reuses an
    // address. The lower snapshot map never owns or dereferences a render box.
    static NeverDestroyed<SingleThreadWeakHashMap<const RenderBoxModelObject, StyleAnchorDependencyIdentifier>> identifiers;
    static StyleAnchorDependencyIdentifier nextIdentifier;
    return identifiers.get().ensure(box, [] {
        RELEASE_ASSERT(nextIdentifier < std::numeric_limits<StyleAnchorDependencyIdentifier>::max() - 1);
        return ++nextIdentifier;
    }).iterator->value;
}

class ScopeInvalidationAdapter final : public StyleScopeInvalidationServices {
public:
    explicit ScopeInvalidationAdapter(Document& document)
        : m_document(document)
    {
    }

    bool hasRenderView() const final { return m_document->renderView(); }

    StyleMediaQueryViewportState mediaQueryViewportState() const final
    {
        // This entry point has the same attached-view precondition as before.
        return { m_document->frameView()->layoutSize(), m_document->styleEnvironment()->pageZoomFactor(), m_document->printing() };
    }

    const ComputedStyle* existingStyle(const Element& element) const final
    {
        auto* renderer = element.renderer();
        return renderer ? &renderer->style() : nullptr;
    }

    bool viewportSizeDidChange(Element& element) final
    {
        return Styleable::fromElement(element).viewportSizeDidChange();
    }

    Vector<StyleContainerDependencySnapshot> containerDependencies(StyleResolutionGeneration) const final
    {
        Vector<StyleContainerDependencySnapshot> result;
        auto* view = m_document->renderView();
        if (!view)
            return result;
        for (auto& box : view->containerQueryBoxes()) {
            auto* element = hostElement(box.element());
            if (!element)
                continue;
            retain(*element);
            result.append({ { element, { } }, box.logicalSize(), box.style().containerType() });
        }
        return result;
    }

    Vector<StyleAnchorDependencySnapshot> anchorDependencies(StyleResolutionGeneration) const final
    {
        Vector<StyleAnchorDependencySnapshot> result;
        auto* view = m_document->renderView();
        if (!view || view->anchors().isEmptyIgnoringNullReferences())
            return result;
        auto anchorMap = AnchorPositionEvaluator::makeAnchorPositionedForAnchorMap(m_document->styleScope().anchorPositionedToAnchorMap());
        for (auto& box : view->anchors()) {
            StyleAnchorDependencySnapshot snapshot;
            snapshot.identifier = identifierForAnchor(box);
            if (auto* element = box.element()) {
                auto styleable = Styleable::fromElement(*element);
                retain(styleable.element);
                snapshot.anchor = { &styleable.element, styleable.pseudoElementIdentifier };
            }
            snapshot.absoluteBounds = box.absoluteBoundingBoxRect();
            for (auto* block = box.containingBlock(); block; block = block->containingBlock()) {
                if (block->canContainAbsolutelyPositionedObjects())
                    snapshot.containingBlockSizes.append(block->contentBoxSize());
            }
            if (auto dependents = anchorMap.getOptional(box)) {
                for (auto& dependent : *dependents) {
                    // The reverse map already selected the existing pseudo.
                    // Keep the actual target rather than normalizing to its host.
                    retain(dependent);
                    snapshot.dependents.append({ dependent.ptr(), { } });
                }
            }
            result.append(WTF::move(snapshot));
        }
        return result;
    }

    Vector<StyleElementIdentity> positionTryDependencies(StyleResolutionGeneration) const final
    {
        Vector<StyleElementIdentity> result;
        auto* view = m_document->renderView();
        if (!view)
            return result;
        for (auto& box : view->positionTryBoxes()) {
            if (!AnchorPositionEvaluator::overflowsInsetModifiedContainingBlock(box))
                continue;
            if (auto* element = hostElement(box.element())) {
                retain(*element);
                result.append({ element, { } });
            }
        }
        return result;
    }

    void applyInvalidations(std::span<const StyleInvalidation> invalidations) final
    {
        for (auto& invalidation : invalidations) {
            RefPtr element = invalidation.identity.element;
            if (element && invalidation.identity.pseudoElementIdentifier)
                element = element->pseudoElementIfExists(*invalidation.identity.pseudoElementIdentifier);
            if (!element)
                continue;
            if (invalidation.reasons.contains(StyleInvalidationReason::Layout)) {
                if (auto* renderer = element->renderer())
                    renderer->setNeedsLayout();
            }
            if (invalidation.reasons.contains(StyleInvalidationReason::Style))
                element->invalidateStyle();
        }
    }

    void requestStylePass(OptionSet<StyleInvalidationReason>) final
    {
        m_document->scheduleStyleRecalc();
    }

    void publishRootStyleChanges(const StyleRootStyleChanges& changes) final
    {
        if (changes.initialContainingBlockUpdate) {
            if (auto* view = m_document->renderView())
                view->setStyle(ComputedStyle::clone(*changes.initialContainingBlockUpdate));
        }
    }

    void updateAnchorScrollAdjustments() final
    {
        if (auto* view = m_document->renderView())
            AnchorPositionEvaluator::updateScrollAdjustments(*view);
    }

private:
    static Element* hostElement(Element* element)
    {
        if (auto* pseudo = dynamicDowncast<PseudoElement>(element))
            return pseudo->hostElement();
        return element;
    }

    void retain(Element& element) const { m_retainedElements.append(element); }

    Ref<Document> m_document;
    mutable Vector<Ref<Element>> m_retainedElements;
};

std::unique_ptr<StyleScopeInvalidationServices> createScopeInvalidationServices(Document& document)
{
    return std::make_unique<ScopeInvalidationAdapter>(document);
}

} // namespace

void initializeScopeInvalidationServices()
{
    StyleDOMServices::singleton().setScopeInvalidationServicesFactory(createScopeInvalidationServices);
}

} // namespace WebCore::StyleCompose

namespace WebCore::Style {

// Transitional P11/R entry: Update owns traversal/application, so only this
// upper overload knows its type. Relation selection and flags remain lower.
void commitRelations(std::unique_ptr<Relations> relations, Update& update)
{
    commitRelations(WTF::move(relations), [&update](Element& element) { return update.elementStyle(element); });
}

} // namespace WebCore::Style
