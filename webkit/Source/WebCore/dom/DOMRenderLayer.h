// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/OrderedHashSet.h>
#include <wtf/text/AtomString.h>

namespace WebCore {

class BrowsingContext;
class IntersectionObserver;
class CachedImage;
class Document;
class DocumentExtension;
class DOMSVGRenderLayer;
class DocumentLayoutQueries;
class EditingLayoutQueries;
class Element;
class FormControlRendererOperations;
class FormControlTheme;
class HTMLOListElement;
class Node;
class RendererHandle;
class Text;
class ViewTransition;
struct ViewTransitionCapturedFacts;
template<typename> class ExceptionOr;

// G3 D1: the render layer as the DOM sees it (IR implements it in rendering/RenderDOMServices.cpp).
class DOMRenderLayer {
public:
    virtual ~DOMRenderLayer() = default;

    // D2/C6: the render extension of a document (owns RenderView, the pending render tree update).
    virtual std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) = 0;

    // P0b (N1): the renderer of a node as the DOM-facing handle (null: the node has no renderer). Node::renderer()
    // returns the render layer's own type, which dom cannot name; N2 turns Node::m_renderer into a RendererHandle*
    // and this operation into an inline read of it.
    virtual RendererHandle* rendererHandle(const Node&) = 0;

    virtual ExceptionOr<void> captureOldViewTransitionState(ViewTransition&) = 0;
    virtual void activateViewTransition(ViewTransition&) = 0;
    virtual void handleViewTransitionFrame(ViewTransition&) = 0;
    virtual void clearViewTransition(ViewTransition&) = 0;
    virtual bool viewTransitionDocumentElementIsCaptured(const ViewTransition&) = 0;

    virtual bool updateIntersectionObservations(IntersectionObserver&, const BrowsingContext&) = 0;

    virtual const OrderedHashSet<AtomString>& viewTransitionCapturedNames(const ViewTransition&) = 0;
    virtual std::optional<ViewTransitionCapturedFacts> viewTransitionCapturedElementFacts(const ViewTransition&, const AtomString&) = 0;
    // ImageLoader's renderer updates. Generated content does not belong to the loader.
    virtual void resetImageLoaderAnimation(Element&) = 0;
    virtual void updateImageLoaderRenderer(Element&, CachedImage*, bool imageComplete) = 0;
    virtual bool imageLoaderContentIsVisible(const Element&) = 0;

    // D9 and D10.
    virtual DocumentLayoutQueries& layoutQueries(Document&) = 0;
    virtual FormControlTheme& formControlTheme() = 0;
    virtual FormControlRendererOperations& formControlRenderers() = 0; // P0b (H2): select, progress and meter renderer operations
    virtual EditingLayoutQueries& editingLayout() = 0; // P0b (ED): the line-box half of the editing model (decision O3 (b)), defined in rendering/editing/RenderEditingServices.cpp

    // P0b (SV2): what svgdom asks of the renderers (dom/DOMSVGLayers.h).
    virtual DOMSVGRenderLayer& svg() = 0;

    // P0b (N1): WidgetHierarchyUpdatesSuspensionScope's constructor and destructor (a counted scope; the widgets that
    // moved while it was open are re-parented when the outermost one closes). Use the RAII class of
    // dom/WidgetHierarchyUpdatesScope.h. With no render layer there are no widgets: nothing to do.
    virtual void suspendWidgetHierarchyUpdates() = 0;
    virtual void resumeWidgetHierarchyUpdates() = 0;

    // RenderTreeUpdater's static teardown entry points that ContainerNode, Element, ShadowRoot and slot
    // assignment call today.
    virtual void tearDownRenderers(Element&) = 0;
    virtual void tearDownRenderersForShadowRootInsertion(Element&) = 0;
    virtual void tearDownRenderersAfterSlotChange(Element& host) = 0;
    virtual void tearDownRenderer(Text&) = 0;

    // P0b (H3): RenderListItem::updateItemValuesForOrderedList and itemCountForOrderedList (HTMLOListElement's start and
    // reversed attributes, itemCount). With no render layer there are no list items: nothing to update, count 0.
    virtual void updateOrderedListItemValues(const HTMLOListElement&) = 0;
    virtual unsigned orderedListItemCount(const HTMLOListElement&) = 0;
};

} // namespace WebCore
