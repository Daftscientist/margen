// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderViewOf.h"
#include "StyleScopeInvalidationAdapter.h"

#include <WebCore/G4AnchorGeometry.h>
#include <WebCore/G4AnchorScrollSnapshots.h>
#include "ContainerNodeInlines.h"
#include "Element.h"
#include "LocalFrameViewBase.h"
#include "PseudoElement.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle.h"
#include "StyleDocumentScope.h"
#include "StyleEnvironment.h"
#include "StyleQueryFactsAdapter.h"
#include "StyleResolutionSessionAssembly.h"
#include "StyleResolverInputsAdapter.h"
#include "StyleScopeInvalidationServices.h"
#include "StyleAnchorSessionAdapter.h"
#include "StyleableInlines.h"
#include "StyleableRenderAdapter.h"
#include <limits>
#include <wtf/NeverDestroyed.h>

namespace WebCore::StyleCompose {

using namespace Style;

namespace {

StyleAnchorDependencyIdentifier newAnchorIdentifier()
{
    static StyleAnchorDependencyIdentifier nextIdentifier;
    RELEASE_ASSERT(nextIdentifier < std::numeric_limits<StyleAnchorDependencyIdentifier>::max() - 1);
    return ++nextIdentifier;
}

// Whether the anchor had a box when its elements were placed, and has none any more: it left the document, or is not displayed.
// The weak pointer of an anchor that was never found has nothing behind it, not even the record of a dead box.
bool hasLostItsBox(const ResolvedAnchor& anchor)
{
    return !anchor.renderer && !anchor.renderer.isHashTableEmptyValue();
}

StyleAnchorDependencyIdentifier identifierForAnchor(const RenderBoxModelObject& box)
{
    // Weak keys distinguish reconstruction even when the allocator reuses an
    // address. The lower snapshot map never owns or dereferences a render box.
    static NeverDestroyed<SingleThreadWeakHashMap<const RenderBoxModelObject, StyleAnchorDependencyIdentifier>> identifiers;
    return identifiers.get().ensure(box, newAnchorIdentifier).iterator->value;
}

// The live services of one document. Long-lived: owned by the document's style scope, so it refers to the document
// without keeping it alive. Elements it hands out in the dependency lists are retained from beginGeneration to
// endGeneration only.
class LiveDocumentStyleServices final : public StyleScopeInvalidationServices {
public:
    explicit LiveDocumentStyleServices(Document& document)
        : m_document(document)
        , m_client(document)
    {
    }

    bool hasRenderView() const final { return renderViewOf(m_document.get()); }

    StyleElementRenderFacts elementFacts(const Styleable& styleable, StyleResolutionGeneration) const final { return liveElementFacts(styleable); }
    ContainerQueryFacts containerFacts(const Element& element, StyleResolutionGeneration) const final { return StyleQueryFactsAdapter::containerFacts(element); }
    std::unique_ptr<ComputedStyle> copyExistingStyle(const Styleable& styleable, StyleResolutionGeneration) const final
    {
        CheckedPtr renderer = StyleableRenderAdapter::renderer(styleable);
        if (!renderer)
            return nullptr;
        return ComputedStyle::clonePtr(renderer->style());
    }
    StyleViewportInputs viewportInputs(StyleResolutionGeneration) const final { return liveViewportInputs(m_document); }
    bool canRender3DTransforms() const final { return StyleQueryFactsAdapter::canRender3DTransforms(m_document); }
    // Each query builds its own synchronous geometry context, so a second anchor lookup never reuses a rectangle.
    std::unique_ptr<AnchorEvaluationContext> makeAnchorEvaluationContext(StyleResolutionGeneration) const final { return StyleAnchorSessionAdapter::makeLiveContext(); }

    StyleResolutionGeneration beginGeneration() final
    {
        m_retainedElements.clear();
        return ++m_generation;
    }
    void endGeneration() final { m_retainedElements.clear(); }

    StyleMediaQueryViewportState mediaQueryViewportState() const final
    {
        // The same answer the document gave before its render state existed.
        return environmentMediaQueryViewportState(m_document);
    }

    Vector<StyleContainerDependencySnapshot> containerDependencies(StyleResolutionGeneration) const final
    {
        Vector<StyleContainerDependencySnapshot> result;
        auto* view = renderViewOf(m_document.get());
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
        auto* view = renderViewOf(m_document.get());
        if (!view)
            return result;
        auto& anchorPositionedMap = Style::anchorPositionedToAnchorMap(m_document.get());
        appendLostAnchors(anchorPositionedMap, result);
        if (view->anchors().isEmptyIgnoringNullReferences())
            return result;
        auto anchorMap = G4AnchorGeometry::makeAnchorPositionedForAnchorMap(anchorPositionedMap);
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
        auto* view = renderViewOf(m_document.get());
        if (!view)
            return result;
        for (auto& box : view->positionTryBoxes()) {
            if (!G4AnchorGeometry::overflowsInsetModifiedContainingBlock(box))
                continue;
            if (auto* element = hostElement(box.element())) {
                retain(*element);
                result.append({ element, { } });
            }
        }
        return result;
    }

    // The actions are the live client's (the same implementation a resolution session owns).
    void applyInvalidations(std::span<const StyleInvalidation> invalidations) final { m_client.applyInvalidations(invalidations); }
    void requestStylePass(OptionSet<StyleInvalidationReason> reasons) final { m_client.requestStylePass(reasons); }
    void publishRootStyleChanges(const StyleRootStyleChanges& changes) final { m_client.publishRootStyleChanges(changes); }
    void updateRenderViewFontCascade() final { m_client.updateRenderViewFontCascade(); }

    void updateAnchorScrollAdjustments() final
    {
        if (auto* view = renderViewOf(m_document.get()))
            G4AnchorScrollSnapshots::updateScrollAdjustments(*view);
    }

private:
    // An element whose anchor lost its box has to look for another one, or go where it is without. No box is left to report
    // that, so the anchor is reported here under a new identifier, which counts as a change. That happens once: resolving the
    // element's style again also replaces its list of anchors.
    void appendLostAnchors(const AnchorPositionedToAnchorMap& anchorPositionedMap, Vector<StyleAnchorDependencySnapshot>& result) const
    {
        for (auto& [weakStyleable, entry] : anchorPositionedMap) {
            auto styleable = weakStyleable.styleable();
            if (!styleable || !entry.anchors.containsIf(hasLostItsBox))
                continue;
            RefPtr element = &styleable->element;
            if (styleable->pseudoElementIdentifier)
                element = element->pseudoElementIfExists(*styleable->pseudoElementIdentifier);
            if (!element)
                continue;
            retain(*element);
            StyleAnchorDependencySnapshot snapshot;
            snapshot.identifier = newAnchorIdentifier();
            snapshot.dependents.append({ element.get(), { } });
            result.append(WTF::move(snapshot));
        }
    }

    static Element* hostElement(Element* element)
    {
        if (auto* pseudo = dynamicDowncast<PseudoElement>(element))
            return pseudo->hostElement();
        return element;
    }

    void retain(Element& element) const { m_retainedElements.append(element); }

    CheckedRef<Document> m_document;
    LiveInvalidationClient m_client;
    StyleResolutionGeneration m_generation { 0 };
    mutable Vector<Ref<Element>> m_retainedElements;
};

} // namespace

static DocumentServicesDecorator s_decorator;

DocumentServicesDecorator setDocumentServicesDecorator(DocumentServicesDecorator decorator)
{
    return std::exchange(s_decorator, decorator);
}

void bindDocumentStyleServices(Document& document)
{
    std::unique_ptr<StyleScopeInvalidationServices> services = std::make_unique<LiveDocumentStyleServices>(document);
    if (s_decorator)
        services = s_decorator(WTF::move(services), document);
    Style::documentScope(document).exchangeServices(WTF::move(services));
}

} // namespace WebCore::StyleCompose
