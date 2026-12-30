// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "RenderDOMServices.h"

#include "CachedImage.h"
#include "EditingLayoutQueries.h"
#include "LegacyRenderSVGImage.h"
#include "RenderImage.h"
#include "RenderImageResource.h"
#include "RenderSVGImage.h"
#include "CaretPosition.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMRect.h"
#include "DOMRectList.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "HTMLAreaElement.h"
#include "HTMLBodyElement.h"
#include "HTMLImageElement.h"
#include "HTMLOptGroupElement.h"
#include "HTMLOptionElement.h"
#include "HTMLSelectElement.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "DocumentInteraction.h"
#include "RenderTextControlSingleLine.h"
#include "ScrollIntoViewOptions.h"
#include "ScrollRectToVisibleOptions.h"
#include "ScrollSnapOffsetsInfo.h"
#include "ScrollingConstraints.h"
#include "ScrollToOptions.h"
#include "LocalFrameViewBase.h"
#include "NodeInlines.h"
#include "NodeRendererInlines.h"
#include "GeometryUtilities.h"
#include "PseudoElement.h"
#include "Range.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFragmentedFlow.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderListBox.h"
#include "RenderObjectInlines.h"
#include "RenderSVGDOMUpdates.h"
#include "RenderSVGInline.h"
#include "RenderSVGModelObject.h"
#include "RenderTreeTheme.h"
#include "RenderTreeTeardown.h"
#include "RenderView.h"
#include "RenderWidget.h"
#include "Settings.h"
#include "SVGElement.h"
#include "ScrollBehavior.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "SimpleRange.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleEnvironment.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleRenderValueOverloads.h"
#include "TreeScope.h"
#include <wtf/NeverDestroyed.h>

#include "RenderText.h"
#include "RenderImage.h"
#include "HTMLElement.h"
#include "RenderReplaced.h"
#include "RenderedDocumentMarker.h"
#include <wtf/text/TextStream.h>

namespace WebCore {


static RenderImageResource* imageLoaderResource(Element& element)
{
    auto* renderer = element.renderer();
    if (!renderer)
        return nullptr;

    // We don't return style generated image because it doesn't belong to the ImageLoader.
    // See <https://bugs.webkit.org/show_bug.cgi?id=42840>
    if (auto* renderImage = dynamicDowncast<RenderImage>(*renderer); renderImage && !renderImage->isGeneratedContent())
        return &renderImage->imageResource();

    if (auto* svgImage = dynamicDowncast<LegacyRenderSVGImage>(*renderer))
        return &svgImage->imageResource();

    if (auto* svgImage = dynamicDowncast<RenderSVGImage>(*renderer))
        return &svgImage->imageResource();

    return nullptr;
}

void RenderDOMServices::resetImageLoaderAnimation(Element& element)
{
    if (CheckedPtr resource = imageLoaderResource(element))
        resource->resetAnimation();
}

void RenderDOMServices::updateImageLoaderRenderer(Element& element, CachedImage* image, bool imageComplete)
{
    CheckedPtr imageResource = imageLoaderResource(element);
    if (!imageResource)
        return;

    // Preserve the loader's flicker guard when changing incomplete images.
    RefPtr cachedImage = imageResource->cachedImage();
    if (image != cachedImage && (imageComplete || !cachedImage))
        imageResource->setCachedImage(image);
}

bool RenderDOMServices::imageLoaderContentIsVisible(const Element& element)
{
    CheckedPtr renderReplaced = dynamicDowncast<RenderReplaced>(element.renderer());
    return renderReplaced && renderReplaced->isContentLikelyVisibleInViewport();
}

// MARK: Layout query helpers. Copies of the file-local helpers of dom/Element.cpp and dom/TreeScope.cpp that
// the moved bodies use; the originals go with the DOM members (N1, N2) when their callers switch.

static int adjustContentsScrollPositionOrSizeForZoom(int value, const StyleEnvironment& environment)
{
    double zoomFactor = environment.pageZoomFactor() * environment.frameScaleFactor();
    if (zoomFactor == 1)
        return value;
    // FIXME (webkit.org/b/189397): Why can't we just ceil/floor?
    // Needed because of truncation (rather than rounding) when scaling up.
    if (zoomFactor > 1)
        value++;
    return static_cast<int>(value / zoomFactor);
}

enum LegacyCSSOMElementMetricsRoundingStrategy { Round, Floor };

static int convertToNonSubpixelValue(double value, const LegacyCSSOMElementMetricsRoundingStrategy roundStrategy = Round)
{
    return roundStrategy == Round ? std::round(value) : std::floor(value);
}

static double NODELETE localZoomForRenderer(const RenderElement& renderer)
{
    // FIXME: This does the wrong thing if two opposing zooms are in effect and canceled each
    // other out, but the alternative is that we'd have to crawl up the whole render tree every
    // time (or store an additional bit in the Style::ComputedStyle to indicate that a zoom was specified).
    double zoomFactor = 1;
    if (renderer.style().usedZoom() != 1) {
        // Need to find the nearest enclosing RenderElement that set up
        // a differing zoom, and then we divide our result by it to eliminate the zoom.
        auto* prev = &renderer;
        for (auto* curr = prev->parent(); curr; curr = curr->parent()) {
            if (curr->style().usedZoom() != prev->style().usedZoom()) {
                zoomFactor = Style::evaluate<double>(prev->style().zoom());
                break;
            }
            prev = curr;
        }
        if (prev->isRenderView())
            zoomFactor = Style::evaluate<double>(prev->style().zoom());
    }
    return zoomFactor;
}

static int adjustOffsetForZoomAndSubpixelLayout(RenderBoxModelObject& renderer, const LayoutUnit& offset)
{
    auto offsetLeft = LayoutUnit { roundToInt(offset) };
    double zoomFactor = localZoomForRenderer(renderer);
    if (zoomFactor == 1)
        return convertToNonSubpixelValue(offsetLeft, Floor);
    return convertToNonSubpixelValue(offsetLeft / zoomFactor, Round);
}

static HTMLSelectElement* owningSelectElement(const Element& element)
{
    if (auto* optionElement = dynamicDowncast<HTMLOptionElement>(element))
        return optionElement->ownerSelectElement();

    if (auto* optGroupElement = dynamicDowncast<HTMLOptGroupElement>(element))
        return optGroupElement->ownerSelectElement();

    return nullptr;
}

static std::optional<std::pair<CheckedRef<RenderListBox>, LayoutRect>> listBoxElementBoundingBox(const Element& element)
{
    RefPtr selectElement = owningSelectElement(element);
    if (!selectElement)
        return std::nullopt;

    CheckedPtr listBoxRenderer = dynamicDowncast<RenderListBox>(selectElement->renderer());
    if (!listBoxRenderer)
        return std::nullopt;

    std::optional<LayoutRect> boundingBox;
    if (RefPtr optionElement = dynamicDowncast<HTMLOptionElement>(element))
        boundingBox = listBoxRenderer->localBoundsOfOption(*optionElement);
    else if (RefPtr optGroupElement = dynamicDowncast<HTMLOptGroupElement>(element))
        boundingBox = listBoxRenderer->localBoundsOfOptGroup(*optGroupElement);

    if (!boundingBox)
        return { };

    return std::pair<CheckedRef<RenderListBox>, LayoutRect> { listBoxRenderer.releaseNonNull(), boundingBox.value() };
}

static bool NODELETE shouldObtainBoundsFromBoxModel(const Element* element)
{
    ASSERT(element);
    if (!element->renderer())
        return false;

    if (is<RenderBoxModelObject>(element->renderer()))
        return true;

    if (is<RenderSVGModelObject>(element->renderer()))
        return true;

    return false;
}

static bool layoutOverflowRectContainsAllDescendants(const RenderBox& renderBox)
{
    if (renderBox.isRenderView())
        return true;

    if (!renderBox.element())
        return false;

    // If there are any position:fixed inside of us, game over.
    if (auto* viewPositionedOutOfFlowBoxes = renderBox.view().outOfFlowBoxes()) {
        for (auto& viewPositionedOutOfFlowBox : *viewPositionedOutOfFlowBoxes) {
            if (&viewPositionedOutOfFlowBox == &renderBox)
                continue;
            if (viewPositionedOutOfFlowBox.isFixedPositioned() && renderBox.element()->contains(viewPositionedOutOfFlowBox.element()))
                return false;
        }
    }

    if (renderBox.canContainAbsolutelyPositionedObjects()) {
        // Our layout overflow will include all descendant positioned elements.
        return true;
    }

    // This renderer may have positioned descendants whose containing block is some ancestor.
    if (auto* containingBlock = RenderObject::containingBlockForPositionType(PositionType::Absolute, renderBox)) {
        if (auto* outOfFlowBoxes = containingBlock->outOfFlowBoxes()) {
            for (auto& outOfFlowBox : *outOfFlowBoxes) {
                if (&outOfFlowBox == &renderBox)
                    continue;
                if (renderBox.element()->contains(outOfFlowBox.element()))
                    return false;
            }
        }
    }
    return false;
}

// A document without a page has no host, but it does have a view and a style environment, and they are all this needs.
static std::optional<LayoutPoint> absolutePointIfNotClipped(Document& document, const LayoutPoint& clientPoint)
{
    if (!document.styleEnvironment() || !document.frameView())
        return std::nullopt;

    const auto& settings = document.settings();
    if (settings.visualViewportEnabled() && settings.clientCoordinatesRelativeToLayoutViewport()) {
        document.updateLayout();
        if (!document.frameView() || !document.hasLivingRenderTree())
            return std::nullopt;
        RefPtr view = document.frameView();
        FloatPoint layoutViewportPoint = view->host().clientToLayoutViewportPoint(clientPoint);
        FloatRect layoutViewportBounds({ }, view->layoutViewportRect().size());
        if (!layoutViewportBounds.contains(layoutViewportPoint))
            return std::nullopt;
        return LayoutPoint(view->host().layoutViewportToAbsolutePoint(layoutViewportPoint));
    }

    CheckedPtr view = document.frameView();
    auto* environment = document.styleEnvironment();
    float scaleFactor = environment->pageZoomFactor() * environment->frameScaleFactor();

    LayoutPoint absolutePoint = clientPoint;
    absolutePoint.scale(scaleFactor);
    absolutePoint.moveBy(view->contentsScrollPosition());

    LayoutRect visibleRect;
    visibleRect = view->visibleContentRect();
    if (visibleRect.contains(absolutePoint))
        return absolutePoint;
    return std::nullopt;
}

// MARK: RenderDOMServices.

RenderDOMServices& RenderDOMServices::singleton()
{
    static NeverDestroyed<RenderDOMServices> services;
    return services.get();
}

std::unique_ptr<DocumentExtension> RenderDOMServices::createDocumentExtension(Document& document)
{
    return makeUnique<RenderDocumentExtension>(document);
}

void RenderDOMServices::suspendWidgetHierarchyUpdates()
{
    WidgetHierarchyUpdatesSuspensionScope::suspend();
}

void RenderDOMServices::resumeWidgetHierarchyUpdates()
{
    WidgetHierarchyUpdatesSuspensionScope::resume();
}

DocumentLayoutQueries& RenderDOMServices::layoutQueries(Document& document)
{
    // This layer answers from renderers. A document without a render tree and without a view to give it one is no concern of
    // it: such a document may be laid out in another way (DOMLayerRegistry::registerLayoutQueries()), and it keeps the answers
    // it had before a program that uses both kinds of document registered this layer.
    if (m_layerBefore && !document.frameView() && !renderViewOf(document))
        return m_layerBefore->layoutQueries(document);
    return *this;
}

FormControlTheme& RenderDOMServices::formControlTheme()
{
    return RenderTreeTheme::singleton().formControlTheme();
}

// G3 SV2 (P0b): the SVG element -> renderer operations live in rendering/svg/RenderSVGDOMUpdates.cpp.
DOMSVGRenderLayer& RenderDOMServices::svg()
{
    return RenderSVGDOMUpdates::singleton();
}

void RenderDOMServices::tearDownRenderers(Element& element)
{
    RenderTreeTeardown::tearDownRenderers(element);
}

void RenderDOMServices::tearDownRenderersForShadowRootInsertion(Element& element)
{
    RenderTreeTeardown::tearDownRenderersForShadowRootInsertion(element);
}

void RenderDOMServices::tearDownRenderersAfterSlotChange(Element& host)
{
    RenderTreeTeardown::tearDownRenderersAfterSlotChange(host);
}

void RenderDOMServices::tearDownRenderer(Text& text)
{
    RenderTreeTeardown::tearDownRenderer(text);
}

// MARK: Element (CSSOM View): the bodies of Element::offsetLeft() ... Element::scrollHeight() after their layout updates.

int RenderDOMServices::offsetLeft(Element& element)
{
    if (CheckedPtr renderer = element.renderBoxModelObject())
        return adjustOffsetForZoomAndSubpixelLayout(*renderer, renderer->offsetLeft());
    return 0;
}

int RenderDOMServices::offsetTop(Element& element)
{
    if (CheckedPtr renderer = element.renderBoxModelObject())
        return adjustOffsetForZoomAndSubpixelLayout(*renderer, renderer->offsetTop());
    return 0;
}

int RenderDOMServices::offsetWidth(Element& element)
{
    if (CheckedPtr renderer = element.renderBoxModelObject()) {
        auto offsetWidth = LayoutUnit { roundToInt(renderer->offsetWidth()) };
        return convertToNonSubpixelValue(Style::adjustLayoutUnitForAbsoluteZoom(offsetWidth, *renderer).toDouble());
    }
    return 0;
}

int RenderDOMServices::offsetHeight(Element& element)
{
    if (CheckedPtr renderer = element.renderBoxModelObject()) {
        auto offsetHeight = LayoutUnit { roundToInt(renderer->offsetHeight()) };
        return convertToNonSubpixelValue(Style::adjustLayoutUnitForAbsoluteZoom(offsetHeight, *renderer).toDouble());
    }
    return 0;
}

Element* RenderDOMServices::offsetParent(Element& element)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return nullptr;
    CheckedPtr offsetParent = renderer->offsetParent();
    return offsetParent ? offsetParent->element() : nullptr;
}

int RenderDOMServices::clientLeft(Element& element)
{
    if (CheckedPtr renderer = element.renderBox()) {
        auto clientLeft = LayoutUnit { roundToInt(renderer->borderLeft()) };
        return convertToNonSubpixelValue(Style::adjustLayoutUnitForAbsoluteZoom(clientLeft, *renderer).toDouble());
    }
    return 0;
}

int RenderDOMServices::clientTop(Element& element)
{
    if (CheckedPtr renderer = element.renderBox()) {
        auto clientTop = LayoutUnit { roundToInt(renderer->borderTop()) };
        return convertToNonSubpixelValue(Style::adjustLayoutUnitForAbsoluteZoom(clientTop, *renderer).toDouble());
    }
    return 0;
}

int RenderDOMServices::clientWidth(Element& element)
{
    Ref document = element.document();

    if (!document->hasLivingRenderTree())
        return 0;

    CheckedRef renderView = *renderViewOf(document.get());

    // When in strict mode, clientWidth for the document element should return the width of the containing frame.
    // When in quirks mode, clientWidth for the body element should return the width of the containing frame.
    bool inQuirksMode = document->inQuirksMode();
    if ((!inQuirksMode && document->documentElement() == &element) || (inQuirksMode && element.isHTMLElement() && document->bodyOrFrameset() == &element))
        return Style::adjustForAbsoluteZoom(protect(renderView->frameView())->layoutWidth(), renderView);

    if (CheckedPtr renderer = element.renderBox()) {
        auto clientWidth = LayoutUnit { roundToInt(renderer->paddingBoxWidth()) };
        // clientWidth/Height is the visual portion of the box content, not including
        // borders or scroll bars, but includes padding. And per
        // https://www.w3.org/TR/CSS2/tables.html#model,
        // table wrapper box is a principal block box that contains the table box
        // itself and any caption boxes, and table grid box is a block-level box that
        // contains the table's internal table boxes. When table's border is specified
        // in CSS, the border is added to table grid box, not table wrapper box.
        // Currently, WebKit doesn't have table wrapper box, and we are supposed to
        // retrieve clientWidth/Height from table wrapper box, not table grid box. So
        // when we retrieve clientWidth/Height, it includes table's border size.
        if (renderer->isRenderTable()) {
            if (renderer->style().boxSizing() == BoxSizing::ContentBox)
                clientWidth += renderer->paddingLeft() + renderer->paddingRight();
            clientWidth += renderer->borderLeft() + renderer->borderRight();
        }
        return convertToNonSubpixelValue(Style::adjustLayoutUnitForAbsoluteZoom(clientWidth, *renderer).toDouble());
    }
    return 0;
}

int RenderDOMServices::clientHeight(Element& element)
{
    Ref document = element.document();
    if (!document->hasLivingRenderTree())
        return 0;

    CheckedRef renderView = *renderViewOf(document.get());

    // When in strict mode, clientHeight for the document element should return the height of the containing frame.
    // When in quirks mode, clientHeight for the body element should return the height of the containing frame.
    bool inQuirksMode = document->inQuirksMode();
    if ((!inQuirksMode && document->documentElement() == &element) || (inQuirksMode && element.isHTMLElement() && document->bodyOrFrameset() == &element))
        return Style::adjustForAbsoluteZoom(protect(renderView->frameView())->layoutHeight(), renderView);

    if (CheckedPtr renderer = element.renderBox()) {
        auto clientHeight = LayoutUnit { roundToInt(renderer->paddingBoxHeight()) };
        // clientWidth/Height is the visual portion of the box content, not including
        // borders or scroll bars, but includes padding. And per
        // https://www.w3.org/TR/CSS2/tables.html#model,
        // table wrapper box is a principal block box that contains the table box
        // itself and any caption boxes, and table grid box is a block-level box that
        // contains the table's internal table boxes. When table's border is specified
        // in CSS, the border is added to table grid box, not table wrapper box.
        // Currently, WebKit doesn't have table wrapper box, and we are supposed to
        // retrieve clientWidth/Height from table wrapper box, not table grid box. So
        // when we retrieve clientWidth/Height, it includes table's border size.
        if (renderer->isRenderTable()) {
            if (renderer->style().boxSizing() == BoxSizing::ContentBox)
                clientHeight += renderer->paddingTop() + renderer->paddingBottom();
            clientHeight += renderer->borderTop() + renderer->borderBottom();
        }
        return convertToNonSubpixelValue(Style::adjustLayoutUnitForAbsoluteZoom(clientHeight, *renderer).toDouble());
    }
    return 0;
}

// Element::currentCSSZoom() runs document->updateStyleIfNeeded() before this body (it reads the style, not the layout).
double RenderDOMServices::currentCSSZoom(Element& element)
{
    Ref document = element.document();

    float initialZoom = 1.0f;
    if (const auto* environment = document->styleEnvironment()) {
        if (!document->printing())
            initialZoom = environment->pageZoomFactor();
    }

    if (auto* renderer = element.renderer())
        return renderer->style().usedZoom() / initialZoom;
    return 1.0;
}

int RenderDOMServices::scrollLeft(Element& element)
{
    Ref document = element.document();

    if (document->scrollingElement() == &element) {
        if (RefPtr view = document->frameView())
            return adjustContentsScrollPositionOrSizeForZoom(view->contentsScrollPosition().x(), *document->styleEnvironment());
        return 0;
    }

    if (CheckedPtr renderer = element.renderBox())
        return Style::adjustForAbsoluteZoom(renderer->scrollLeft(), *renderer);
    return 0;
}

int RenderDOMServices::scrollTop(Element& element)
{
    Ref document = element.document();

    if (document->scrollingElement() == &element) {
        if (RefPtr view = document->frameView())
            return adjustContentsScrollPositionOrSizeForZoom(view->contentsScrollPosition().y(), *document->styleEnvironment());
        return 0;
    }

    if (CheckedPtr renderer = element.renderBox())
        return Style::adjustForAbsoluteZoom(renderer->scrollTop(), *renderer);
    return 0;
}

// Element::setScrollLeft() logs and updates the layout before this body.
void RenderDOMServices::setScrollLeft(Element& element, int newLeft)
{
    Ref document = element.document();

    auto options = ScrollPositionChangeOptions::createProgrammatic();
    options.animated = useSmoothScrolling(ScrollBehavior::Auto, &element) ? ScrollIsAnimated::Yes : ScrollIsAnimated::No;
    if (options.animated == ScrollIsAnimated::Yes)
        element.setHasEverHadSmoothScroll(true);

    if (document->scrollingElement() == &element) {
        if (RefPtr view = document->frameView()) {
            IntPoint position(clampTo<int>(newLeft * document->styleEnvironment()->pageZoomFactor() * document->styleEnvironment()->frameScaleFactor()), view->scrollY());
            view->setScrollPosition(position, options);
        }
        return;
    }

    if (CheckedPtr renderer = element.renderBox()) {
        int clampedLeft = clampTo<int>(newLeft * renderer->style().usedZoom());
        renderer->setScrollLeft(clampedLeft, options);
        if (auto* scrollableArea = renderer && renderer->layer() ? renderer->layer()->scrollableArea() : nullptr)
            scrollableArea->setScrollShouldClearLatchedState(true);
    }
}

// Element::setScrollTop() logs and updates the layout before this body.
void RenderDOMServices::setScrollTop(Element& element, int newTop)
{
    Ref document = element.document();

    auto options = ScrollPositionChangeOptions::createProgrammatic();
    options.animated = useSmoothScrolling(ScrollBehavior::Auto, &element) ? ScrollIsAnimated::Yes : ScrollIsAnimated::No;
    if (options.animated == ScrollIsAnimated::Yes)
        element.setHasEverHadSmoothScroll(true);

    if (document->scrollingElement() == &element) {
        if (RefPtr view = document->frameView()) {
            IntPoint position(view->scrollX(), clampTo<int>(newTop * document->styleEnvironment()->pageZoomFactor() * document->styleEnvironment()->frameScaleFactor()));
            view->setScrollPosition(position, options);
        }
        return;
    }

    if (CheckedPtr renderer = element.renderBox()) {
        int clampedTop = clampTo<int>(newTop * renderer->style().usedZoom());
        renderer->setScrollTop(clampedTop, options);
        if (auto* scrollableArea = renderer && renderer->layer() ? renderer->layer()->scrollableArea() : nullptr)
            scrollableArea->setScrollShouldClearLatchedState(true);
    }
}

int RenderDOMServices::scrollWidth(Element& element)
{
    Ref document = element.document();

    if (document->scrollingElement() == &element) {
        // FIXME (webkit.org/b/182289): updateLayoutIfDimensionsOutOfDate seems to ignore zoom level change.
        document->updateLayoutIgnorePendingStylesheets();
        if (RefPtr view = document->frameView())
            return adjustContentsScrollPositionOrSizeForZoom(view->contentsWidth(), *document->styleEnvironment());
        return 0;
    }

    if (CheckedPtr renderer = element.renderBox())
        return Style::adjustForAbsoluteZoom(renderer->scrollWidth(), *renderer);
    return 0;
}

int RenderDOMServices::scrollHeight(Element& element)
{
    Ref document = element.document();

    if (document->scrollingElement() == &element) {
        // FIXME (webkit.org/b/182289): updateLayoutIfDimensionsOutOfDate seems to ignore zoom level change.
        document->updateLayoutIgnorePendingStylesheets();
        if (RefPtr view = document->frameView())
            return adjustContentsScrollPositionOrSizeForZoom(view->contentsHeight(), *document->styleEnvironment());
        return 0;
    }

    if (CheckedPtr renderer = element.renderBox())
        return Style::adjustForAbsoluteZoom(renderer->scrollHeight(), *renderer);
    return 0;
}

// MARK: Element geometry.

// Element::boundingAbsoluteRectWithoutLayout(), moved here with N1 (nothing in dom calls it).
static std::optional<std::pair<CheckedPtr<RenderElement>, FloatRect>> boundingAbsoluteRectWithoutLayout(const Element& element)
{
    CheckedPtr renderer = element.renderer();
    Vector<FloatQuad> quads;
    if (auto svgBox = element.svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry)) {
        if (auto localRect = *svgBox)
            quads.append(renderer->localToAbsoluteQuad(*localRect));
    } else if (auto pair = listBoxElementBoundingBox(element)) {
        renderer = WTF::move(pair.value().first);
        quads.append(renderer->localToAbsoluteQuad(FloatQuad { pair.value().second }));
    } else if (shouldObtainBoundsFromBoxModel(&element))
        renderer->absoluteQuads(quads);

    if (quads.isEmpty())
        return std::nullopt;

    return std::make_pair(WTF::move(renderer), unitedBoundingBoxes(quads));
}

// Element::boundingClientRect() after its layout update.
FloatRect RenderDOMServices::boundingClientRect(Element& element)
{
    Ref document = element.document();
    LocalFrameViewBase::AutoPreventLayerAccess preventLayerAccess(document->frameView());
    auto pair = boundingAbsoluteRectWithoutLayout(element);
    if (!pair)
        return { };
    CheckedPtr renderer = WTF::move(pair->first);
    FloatRect result = pair->second;
    document->convertAbsoluteToClientRect(result, renderer->style());
    return result;
}

// Element::getClientRects() after its layout update.
Ref<DOMRectList> RenderDOMServices::clientRects(Element& element)
{
    CheckedPtr renderer = element.renderer();

    Vector<FloatQuad> quads;

    if (auto svgBox = element.svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry)) {
        if (auto localRect = *svgBox)
            quads.append(renderer->localToAbsoluteQuad(*localRect));
    } else if (auto pair = listBoxElementBoundingBox(element)) {
        renderer = WTF::move(pair.value().first);
        quads.append(renderer->localToAbsoluteQuad(FloatQuad { pair.value().second }));
    } else if (shouldObtainBoundsFromBoxModel(&element))
        renderer->absoluteQuads(quads);

    // FIXME: Handle table/inline-table with a caption.

    if (quads.isEmpty())
        return DOMRectList::create();

    protect(element.document())->convertAbsoluteToClientQuads(quads, renderer->style());
    return DOMRectList::create(quads);
}

IntRect RenderDOMServices::boundingBoxInRootViewCoordinates(const Element& element) const
{
    if (CheckedPtr renderer = element.renderer())
        return protect(element.document().frameView())->contentsToRootView(renderer->absoluteBoundingBoxRect());
    return IntRect();
}

std::optional<StickyPosition> RenderDOMServices::stickyPosition(const Element& element, const Element* scrollContainer)
{
    CheckedPtr<const RenderElement> renderer = element.renderer();
    if (!renderer)
        return std::nullopt;
    CheckedPtr<const RenderElement> containerRenderer = scrollContainer ? scrollContainer->renderer() : nullptr;

    CheckedPtr<const RenderElement> sticky = renderer.get();
    while (sticky && sticky.get() != containerRenderer.get() && !sticky->isStickilyPositioned())
        sticky = sticky->containingBlock();
    CheckedPtr stickyBox = sticky.get() != containerRenderer.get() ? dynamicDowncast<RenderBoxModelObject>(sticky.get()) : nullptr;
    if (!stickyBox)
        return std::nullopt;

    // The scroll container can be inside a sticky box itself, which moves both.
    auto movedBySticking = [](const RenderElement& renderer) {
        return renderer.localToAbsolute() - renderer.localToAbsolute({ }, MapCoordinatesMode::IgnoreStickyOffsets);
    };
    StickyPosition position;
    position.offset = movedBySticking(*renderer);
    if (containerRenderer)
        position.offset -= movedBySticking(*containerRenderer);

    StickyPositionViewportConstraints constraints;
    stickyBox->computeStickyPositionConstraints(constraints, stickyBox->constrainingRectForStickyPosition());
    position.anchorsTop = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeTop);
    position.anchorsBottom = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeBottom);
    position.anchorsLeft = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeLeft);
    position.anchorsRight = constraints.hasAnchorEdge(ViewportConstraints::AnchorEdgeRight);
    position.containingBlockRect = constraints.containingBlockRect();
    position.stickyBoxRect = constraints.stickyBoxRect();
    position.topOffset = constraints.topOffset();
    position.bottomOffset = constraints.bottomOffset();
    position.leftOffset = constraints.leftOffset();
    position.rightOffset = constraints.rightOffset();
    return position;
}

LayoutRect RenderDOMServices::absoluteEventBounds(Element& element, bool& boundsIncludeAllDescendantElements, bool& includesFixedPositionElements)
{
    boundsIncludeAllDescendantElements = false;
    includesFixedPositionElements = false;

    if (!element.renderer())
        return LayoutRect();

    LayoutRect result;
    if (auto svgBox = element.svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry)) {
        if (auto localRect = *svgBox)
            result = LayoutRect(protect(element.renderer())->localToAbsoluteQuad(*localRect, MapCoordinatesMode::UseTransforms, &includesFixedPositionElements).boundingBox());
    } else {
        CheckedPtr renderer = element.renderer();
        if (CheckedPtr box = dynamicDowncast<RenderBox>(renderer.get())) {
            bool computedBounds = false;

            if (CheckedPtr fragmentedFlow = box->enclosingFragmentedFlow()) {
                bool wasFixed = false;
                Vector<FloatQuad> quads;
                if (fragmentedFlow->absoluteQuadsForBox(quads, &wasFixed, *box)) {
                    result = LayoutRect(unitedBoundingBoxes(quads));
                    computedBounds = true;
                } else {
                    // Probably columns. Just return the bounds of the multicol block for now.
                    // FIXME: this doesn't handle nested columns.
                    if (CheckedPtr multicolContainer = dynamicDowncast<RenderBox>(fragmentedFlow->parent())) {
                        auto overflowRect = multicolContainer->layoutOverflowRect();
                        result = LayoutRect(multicolContainer->localToAbsoluteQuad(FloatRect(overflowRect), MapCoordinatesMode::UseTransforms, &includesFixedPositionElements).boundingBox());
                        computedBounds = true;
                    }
                }
            }

            if (!computedBounds) {
                LayoutRect overflowRect = box->layoutOverflowRect();
                result = LayoutRect(box->localToAbsoluteQuad(FloatRect(overflowRect), MapCoordinatesMode::UseTransforms, &includesFixedPositionElements).boundingBox());
                boundsIncludeAllDescendantElements = layoutOverflowRectContainsAllDescendants(*box);
            }
        } else
            result = LayoutRect(renderer->absoluteBoundingBoxRect(true /* useTransforms */, &includesFixedPositionElements));
    }

    return result;
}

// MARK: Scrolling and root-view geometry (N1): the bodies of Element::scrollIntoView (both forms), scrollIntoViewIfNeeded,
// scrollIntoViewIfNotVisible, the box part of Element::scrollTo, Element::boundsInRootViewSpace and Element::screenRect
// after the layout updates the DOM members keep running first.

static ScrollAlignment NODELETE toScrollAlignmentForInlineDirection(std::optional<ScrollLogicalPosition> position, WritingMode writingMode)
{
    switch (position.value_or(ScrollLogicalPosition::Nearest)) {
    case ScrollLogicalPosition::Start: {
        switch (writingMode.blockDirection()) {
        case FlowDirection::TopToBottom:
        case FlowDirection::BottomToTop: {
            return writingMode.isInlineLeftToRight() ? ScrollAlignment::alignLeftAlways : ScrollAlignment::alignRightAlways;
        }
        case FlowDirection::LeftToRight:
        case FlowDirection::RightToLeft: {
            return writingMode.isInlineTopToBottom() ? ScrollAlignment::alignTopAlways : ScrollAlignment::alignBottomAlways;
        }
        default:
            ASSERT_NOT_REACHED();
            return ScrollAlignment::alignLeftAlways;
        }
    }
    case ScrollLogicalPosition::Center:
        return ScrollAlignment::alignCenterAlways;
    case ScrollLogicalPosition::End: {
        switch (writingMode.blockDirection()) {
        case FlowDirection::TopToBottom:
        case FlowDirection::BottomToTop: {
            return writingMode.isInlineLeftToRight() ? ScrollAlignment::alignRightAlways : ScrollAlignment::alignLeftAlways;
        }
        case FlowDirection::LeftToRight:
        case FlowDirection::RightToLeft: {
            return writingMode.isInlineTopToBottom() ? ScrollAlignment::alignBottomAlways : ScrollAlignment::alignTopAlways;
        }
        default:
            ASSERT_NOT_REACHED();
            return ScrollAlignment::alignRightAlways;
        }
    }
    case ScrollLogicalPosition::Nearest:
        return ScrollAlignment::alignToEdgeIfNeeded;
    default:
        ASSERT_NOT_REACHED();
        return ScrollAlignment::alignToEdgeIfNeeded;
    }
}

static ScrollAlignment NODELETE toScrollAlignmentForBlockDirection(std::optional<ScrollLogicalPosition> position, WritingMode writingMode)
{
    switch (position.value_or(ScrollLogicalPosition::Start)) {
    case ScrollLogicalPosition::Start: {
        switch (writingMode.blockDirection()) {
        case FlowDirection::TopToBottom:
            return ScrollAlignment::alignTopAlways;
        case FlowDirection::BottomToTop:
            return ScrollAlignment::alignBottomAlways;
        case FlowDirection::LeftToRight:
            return ScrollAlignment::alignLeftAlways;
        case FlowDirection::RightToLeft:
            return ScrollAlignment::alignRightAlways;
        default:
            ASSERT_NOT_REACHED();
            return ScrollAlignment::alignTopAlways;
        }
    }
    case ScrollLogicalPosition::Center:
        return ScrollAlignment::alignCenterAlways;
    case ScrollLogicalPosition::End: {
        switch (writingMode.blockDirection()) {
        case FlowDirection::TopToBottom:
            return ScrollAlignment::alignBottomAlways;
        case FlowDirection::BottomToTop:
            return ScrollAlignment::alignTopAlways;
        case FlowDirection::LeftToRight:
            return ScrollAlignment::alignRightAlways;
        case FlowDirection::RightToLeft:
            return ScrollAlignment::alignLeftAlways;
        default:
            ASSERT_NOT_REACHED();
            return ScrollAlignment::alignBottomAlways;
        }
    }
    case ScrollLogicalPosition::Nearest:
        return ScrollAlignment::alignToEdgeIfNeeded;
    default:
        ASSERT_NOT_REACHED();
        return ScrollAlignment::alignToEdgeIfNeeded;
    }
}

static std::optional<std::pair<SingleThreadWeakPtr<RenderElement>, LayoutRect>> listBoxElementScrollIntoView(const Element& element)
{
    RefPtr selectElement = owningSelectElement(element);
    if (!selectElement)
        return std::nullopt;

    CheckedPtr renderListBox = dynamicDowncast<RenderListBox>(selectElement->renderer());
    if (!renderListBox)
        return std::nullopt;
    
    auto itemIndex = selectElement->listItems().find(&element);
    if (itemIndex != notFound)
        renderListBox->scrollToRevealElementAtListIndex(itemIndex);
    else
        itemIndex = 0;

    auto itemLocalRect = renderListBox->itemBoundingBoxRect({ }, itemIndex);
    return std::pair<SingleThreadWeakPtr<RenderElement>, LayoutRect> { renderListBox.get(), itemLocalRect };
}

// Scrolls the boxes around `renderer` until `absoluteRect` shows. The page does it where there is one, because it scrolls the frames around the
// document too (LocalFrameView::scrollRectToVisible()). A document without a page is in no frame and its viewport does not scroll, so its
// boxes are all there is.
static void scrollRectToVisible(const LayoutRect& absoluteRect, const RenderElement& renderer, bool insideFixed, ScrollRectToVisibleOptions options)
{
    if (auto* interaction = renderer.document().interaction()) {
        interaction->scrollRectToVisible(absoluteRect, renderer, insideFixed, options);
        return;
    }

    if (renderer.isSkippedContent())
        return;

    auto rect = absoluteRect;
    for (CheckedPtr layer = renderer.enclosingLayer(); layer; layer = layer->enclosingContainingBlockLayer(CrossFrameBoundaries::No)) {
        // CSSOM View: the element's own box does not scroll, only those around it.
        if (options.skipScrollingTargetElement == SkipScrollingTargetElement::Yes && &layer->renderer() == &renderer)
            continue;
        if (!layer->shouldTryToScrollForScrollIntoView(options))
            continue;
        if (options.allowScrollingOverflowHidden == AllowScrollingOverflowHidden::No) {
            auto& style = layer->renderer().style();
            if (style.overflowX() == Overflow::Hidden)
                options.alignX = ScrollAlignment::noScroll;
            if (style.overflowY() == Overflow::Hidden)
                options.alignY = ScrollAlignment::noScroll;
        }
        rect = layer->ensureLayerScrollableArea()->scrollRectToVisible(rect, options);
    }
}

void RenderDOMServices::scrollIntoViewWithOptions(Element& element, Variant<bool, ScrollIntoViewOptions>&& arg)
{
    SingleThreadWeakPtr<RenderElement> renderer;
    bool insideFixed = false;
    LayoutRect absoluteBounds;

    if (auto listBoxScrollResult = listBoxElementScrollIntoView(element)) {
        renderer = WTF::move(listBoxScrollResult->first);
        absoluteBounds = listBoxScrollResult->second;

        auto listBoxAbsoluteBounds = renderer->absoluteAnchorRectWithScrollMargin(&insideFixed).marginRect;
        absoluteBounds.moveBy(listBoxAbsoluteBounds.location());
    } else {
        renderer = element.renderer();
        if (!renderer)
            return;

        absoluteBounds = renderer->absoluteAnchorRectWithScrollMargin(&insideFixed).marginRect;
    }

    auto options = WTF::switchOn(arg,
        [&](bool boolArg) -> ScrollIntoViewOptions {
            ScrollIntoViewOptions options;
            // The legacy boolean argument explicitly requests top (true) or bottom (false) alignment,
            // so treat the block axis as author-specified (not eligible for scroll-snap adjustment).
            options.blockPosition = boolArg ? ScrollLogicalPosition::Start : ScrollLogicalPosition::End;
            return options;
        },
        [](ScrollIntoViewOptions options) -> ScrollIntoViewOptions {
            return options;
        }
    );

    auto writingMode = renderer->writingMode();
    auto alignX = toScrollAlignmentForInlineDirection(options.inlinePosition, writingMode);
    auto alignY = toScrollAlignmentForBlockDirection(options.blockPosition, writingMode);
    alignX.disableLegacyHorizontalVisibilityThreshold();

    bool isHorizontal = writingMode.isHorizontal();
    auto physicalAlignX = isHorizontal ? alignX : alignY;
    auto physicalAlignY = isHorizontal ? alignY : alignX;

    // Honor the target's scroll-snap-align even when the scroll container has scroll-snap-type: none, but only
    // for an axis whose alignment the author did not explicitly specify. https://drafts.csswg.org/cssom-view/#determine-the-scroll-into-view-position
    bool blockSpecified = options.blockPosition.has_value();
    bool inlineSpecified = options.inlinePosition.has_value();
    bool adjustX = isHorizontal ? !inlineSpecified : !blockSpecified;
    bool adjustY = isHorizontal ? !blockSpecified : !inlineSpecified;
    adjustScrollAlignmentForScrollSnapAlign(*renderer, adjustX ? &physicalAlignX : nullptr, adjustY ? &physicalAlignY : nullptr);

    auto visibleOptions = ScrollRectToVisibleOptions {
        .revealMode = SelectionRevealMode::Reveal,
        .alignX = physicalAlignX,
        .alignY = physicalAlignY,
        .behavior = options.behavior,
        .skipScrollingTargetElement = SkipScrollingTargetElement::Yes
    };
    scrollRectToVisible(absoluteBounds, *renderer, insideFixed, visibleOptions);
}

void RenderDOMServices::scrollIntoViewAligned(Element& element, bool alignToTop)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return;

    bool insideFixed;
    LayoutRect absoluteBounds = renderer->absoluteAnchorRectWithScrollMargin(&insideFixed).marginRect;

    // Align to the top / bottom and to the closest edge.
    auto alignX = ScrollAlignment::alignToEdgeIfNeeded;
    alignX.disableLegacyHorizontalVisibilityThreshold();

    auto options = ScrollRectToVisibleOptions {
        .revealMode = SelectionRevealMode::Reveal,
        .alignX = alignX,
        .alignY = alignToTop ? ScrollAlignment::alignTopAlways : ScrollAlignment::alignBottomAlways,
        .skipScrollingTargetElement = SkipScrollingTargetElement::Yes
    };

    scrollRectToVisible(absoluteBounds, *renderer, insideFixed, options);
}

void RenderDOMServices::scrollIntoViewIfNeeded(Element& element, bool centerIfNeeded)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return;

    bool insideFixed;
    LayoutRect absoluteBounds = renderer->absoluteAnchorRectWithScrollMargin(&insideFixed).marginRect;

    auto alignX = centerIfNeeded ? ScrollAlignment::alignCenterIfNeeded : ScrollAlignment::alignToEdgeIfNeeded;
    alignX.disableLegacyHorizontalVisibilityThreshold();

    auto options = ScrollRectToVisibleOptions {
        .revealMode = SelectionRevealMode::Reveal,
        .alignX = alignX,
        .alignY = centerIfNeeded ? ScrollAlignment::alignCenterIfNeeded : ScrollAlignment::alignToEdgeIfNeeded,
        .skipScrollingTargetElement = SkipScrollingTargetElement::Yes
    };
    scrollRectToVisible(absoluteBounds, *renderer, insideFixed, options);
}

void RenderDOMServices::scrollIntoViewIfNotVisible(Element& element, bool centerIfNotVisible, AllowScrollingOverflowHidden allowScrollingOverflowHidden)
{
    CheckedPtr renderer = element.renderer();
    if (!renderer)
        return;

    bool insideFixed;
    LayoutRect absoluteBounds = renderer->absoluteAnchorRectWithScrollMargin(&insideFixed).marginRect;
    auto align = centerIfNotVisible ? ScrollAlignment::alignCenterIfNotVisible : ScrollAlignment::alignToEdgeIfNotVisible;
    auto options = ScrollRectToVisibleOptions {
        .revealMode = SelectionRevealMode::Reveal,
        .alignX = align,
        .alignY = align,
        .allowScrollingOverflowHidden = allowScrollingOverflowHidden,
        .skipScrollingTargetElement = SkipScrollingTargetElement::Yes
    };

    scrollRectToVisible(absoluteBounds, *renderer, insideFixed, options);
}

// The part of Element::scrollTo after its scrolling-element check.
void RenderDOMServices::scrollBoxTo(Element& element, const ScrollToOptions& options, ScrollClamping clamping, ScrollSnapPointSelectionMethod snapPointSelectionMethod, std::optional<FloatSize> originalScrollDelta)
{
    // If the element does not have any associated CSS layout box, the element has no associated scrolling box,
    // or the element has no overflow, terminate these steps.
    CheckedPtr renderer = element.renderBox();
    if (!renderer)
        return;

    auto rendererCanScroll = [&] {
        if (CheckedPtr renderTextControlSingleLine = dynamicDowncast<RenderTextControlSingleLine>(*renderer))
            return renderTextControlSingleLine->innerTextElementHasNonVisibleOverflow();
        return renderer->hasNonVisibleOverflow();
    };
    if (!rendererCanScroll())
        return;

    auto scrollToOptions = normalizeNonFiniteCoordinatesOrFallBackTo(options,
        Style::adjustForAbsoluteZoom(renderer->scrollLeft(), *renderer),
        Style::adjustForAbsoluteZoom(renderer->scrollTop(), *renderer)
    );
    IntPoint scrollPosition(
        clampTo<int>(scrollToOptions.left.value() * renderer->style().usedZoom()),
        clampTo<int>(scrollToOptions.top.value() * renderer->style().usedZoom())
    );

    auto animated = useSmoothScrolling(scrollToOptions.behavior, &element) ? ScrollIsAnimated::Yes : ScrollIsAnimated::No;
    if (animated == ScrollIsAnimated::Yes)
        element.setHasEverHadSmoothScroll(true);

    auto scrollPositionChangeOptions = ScrollPositionChangeOptions::createProgrammaticWithOptions(clamping, animated, snapPointSelectionMethod, originalScrollDelta);
    renderer->setScrollPosition(scrollPosition, scrollPositionChangeOptions);
}

// The editing layer, installed by the code that has it (setEditingLayout); until then the DOM's own answers without layout.
static EditingLayoutQueries* installedEditingLayout { nullptr };

void RenderDOMServices::setEditingLayout(EditingLayoutQueries& editingLayout)
{
    installedEditingLayout = &editingLayout;
}

EditingLayoutQueries& RenderDOMServices::editingLayout()
{
    return installedEditingLayout ? *installedEditingLayout : nullEditingLayoutQueries();
}

// The text extraction of Element::innerText after its layout update and the renderer checks.
String RenderDOMServices::innerTextOfContents(Element& element)
{
    return editingLayout().plainText(makeRangeSelectingNodeContents(element), { TextIteratorBehavior::EmitsNewlinesPerInnerTextSpec }, false);
}

// The part of Element::boundsInRootViewSpace after its layout update.
IntRect RenderDOMServices::boundsInRootViewSpace(Element& element)
{
    Ref document = element.document();
    RefPtr view = document->frameView();
    if (!view)
        return IntRect();

    Vector<FloatQuad> quads;

    if (auto svgBox = element.svgLayoutBoundingBox(SVGLayoutBoxQuery::ElementGeometry)) {
        if (auto localRect = *svgBox)
            quads.append(protect(element.renderer())->localToAbsoluteQuad(*localRect));
    } else if (shouldObtainBoundsFromBoxModel(&element)) {
        // Get the bounding rectangle from the box model.
        protect(element.renderer())->absoluteQuads(quads);
    }

    return view->contentsToRootView(enclosingIntRect(unitedBoundingBoxes(quads)));
}

IntRect RenderDOMServices::screenRect(const Element& element) const
{
    if (CheckedPtr renderer = element.renderer())
        return protect(element.document().frameView())->contentsToScreen(renderer->absoluteBoundingBoxRect());
    return IntRect();
}

// MARK: Hit testing (TreeScope::nodeFromPoint(), TreeScope::elementsFromPoint(), Document::caretPositionFromPoint()).

RefPtr<Node> RenderDOMServices::nodeFromPoint(TreeScope& treeScope, const LayoutPoint& clientPoint, LayoutPoint* localPoint, HitTestSource source)
{
    Ref document = treeScope.documentScope();
    auto absolutePoint = absolutePointIfNotClipped(document, clientPoint);
    if (!absolutePoint)
        return nullptr;

    HitTestResult result(absolutePoint.value());
    document->hitTest({ source, HitTestRequest::defaultTypes }, result);
    if (localPoint)
        *localPoint = result.localPoint();
    return result.innerNode();
}

Vector<Ref<Element>> RenderDOMServices::elementsFromPoint(TreeScope& treeScope, double clientX, double clientY, HitTestSource source)
{
    Vector<Ref<Element>> elements;

    Ref document = treeScope.documentScope();
    if (!document->hasLivingRenderTree())
        return elements;

    auto absolutePoint = absolutePointIfNotClipped(document, LayoutPoint(clientX, clientY));
    if (!absolutePoint)
        return elements;

    static constexpr OptionSet hitTypes {
        HitTestRequest::Type::ReadOnly,
        HitTestRequest::Type::Active,
        HitTestRequest::Type::DisallowUserAgentShadowContent,
        HitTestRequest::Type::CollectMultipleElements,
        HitTestRequest::Type::IncludeAllElementsUnderPoint
    };

    HitTestResult result { absolutePoint.value() };
    document->hitTest({ source, hitTypes }, result);

    RefPtr<Node> lastNode;
    auto& nodeSet = result.listBasedTestResult();
    elements.reserveInitialCapacity(nodeSet.size());
    for (auto& listBasedNode : nodeSet) {
        RefPtr<Node> node = treeScope.retargetToScope(listBasedNode);
        while (!is<Element>(node)) {
            node = node->parentInComposedTree();
            if (!node)
                break;
            node = treeScope.retargetToScope(*node);
        }

        if (!node)
            continue;

        if (RefPtr pseudoElement = dynamicDowncast<PseudoElement>(*node))
            node = pseudoElement->hostElement();

        // Prune duplicate entries. A pseudo ::before content above its parent
        // node should only result in one entry.
        if (node == lastNode)
            continue;

        elements.append(uncheckedDowncast<Element>(*node));
        lastNode = node;
    }

    if (auto* rootDocument = dynamicDowncast<Document>(treeScope.rootNode())) {
        if (RefPtr rootElement = rootDocument->documentElement()) {
            if (elements.isEmpty() || elements.last().ptr() != rootElement)
                elements.append(*rootElement);
        }
    }

    return elements;
}

std::optional<BoundaryPoint> RenderDOMServices::caretPositionFromPoint(Document& document, const LayoutPoint& clientPoint, HitTestSource source)
{
    if (!document.hasLivingRenderTree())
        return std::nullopt;

    LayoutPoint localPoint;
    RefPtr node = nodeFromPoint(document, clientPoint, &localPoint, source);
    if (!node)
        return std::nullopt;

    document.updateLayoutIgnorePendingStylesheets();

    CheckedPtr renderer = node->renderer();
    if (!renderer)
        return std::nullopt;

    if (CheckedPtr renderBox = dynamicDowncast<RenderBox>(*renderer); renderBox && isSkippedContentRoot(*renderBox))
        return { { *node, 0 } };

    auto rangeCompliantPosition = renderer->positionForPoint(localPoint, source).parentAnchoredEquivalent();
    if (rangeCompliantPosition.isNull())
        return std::nullopt;

    unsigned offset = rangeCompliantPosition.offsetInContainerNode();
    node = document.retargetToScope(*rangeCompliantPosition.containerNode());
    if (node != rangeCompliantPosition.containerNode())
        offset = 0;

    return { { node.releaseNonNull(), offset } };
}

// MARK: Range (Range::getClientRects() and Range::boundingClientRect() after their layout update).

Ref<DOMRectList> RenderDOMServices::clientRects(const Range& range)
{
    return DOMRectList::create(RenderObject::clientBorderAndTextRects(makeSimpleRange(range)));
}

Ref<DOMRect> RenderDOMServices::boundingClientRect(const Range& range)
{
    return DOMRect::create(unionRectIgnoringZeroRects(RenderObject::clientBorderAndTextRects(makeSimpleRange(range))));
}

Ref<DOMRect> RenderDOMServices::boundingClientRect(const SimpleRange& range)
{
    return DOMRect::create(unionRectIgnoringZeroRects(RenderObject::clientBorderAndTextRects(range)));
}

// MARK: Node::absoluteBoundingRect and MouseRelatedEvent::computeRelativePosition (G3 N2; the dom members keep their layout updates).

LayoutRect RenderDOMServices::absoluteBoundingRect(Node& node, bool* isReplaced)
{
    CheckedPtr hitRenderer = node.renderer();
    if (!hitRenderer) {
        if (auto* area = dynamicDowncast<HTMLAreaElement>(node)) {
            if (RefPtr imageElement = area->imageElement())
                hitRenderer = imageElement->renderer();
        }
    }
    CheckedPtr renderer = hitRenderer.get();
    while (renderer && !renderer->isBody() && !renderer->isDocumentElementRenderer()) {
        if (renderer->isRenderBlock() || renderer->isNonReplacedAtomicInlineLevelBox() || renderer->isBlockLevelReplacedOrAtomicInline()) {
            // FIXME: Is this really what callers want for the "isReplaced" flag?
            *isReplaced = renderer->isBlockLevelReplacedOrAtomicInline();
            return renderer->absoluteBoundingBoxRect();
        }
        renderer = renderer->parent();
    }
    *isReplaced = false;
    return { };
}

MouseEventRelativeLocation RenderDOMServices::mouseEventRelativeLocation(Node& target, const DoublePoint& absoluteLocation, float documentToAbsoluteScaleFactor, const MouseEventRelativeLocation& defaults)
{
    auto result = defaults;
    RefPtr targetNode = &target;

    // Find the target renderer, adjusting for SVG elements.
    auto findTargetRendererAndAdjustedNode = [](const RefPtr<Node>& node) {
        CheckedPtr renderer = node->renderer();
        if (!renderer || !renderer->isSVGRenderer())
            return std::pair { renderer, node };

        // If this is an SVG node, compute the offset to the padding box of the
        // outermost SVG root (== the closest ancestor that has a CSS layout box.).
        while (!renderer->isRenderOrLegacyRenderSVGRoot())
            renderer = renderer->parent();

        // Update the target node to point to the SVG root.
        return std::pair { renderer, protect(renderer->node()) };
    };

    // Adjust offsetLocation to be relative to the target's padding box.
    auto [renderer, adjustedNode] = findTargetRendererAndAdjustedNode(targetNode);
    if (targetNode != adjustedNode)
        targetNode = WTF::move(adjustedNode);

    if (renderer) {
        result.offset = renderer->absoluteToLocal(absoluteLocation, MapCoordinatesMode::UseTransforms);

        if (CheckedPtr boxModel = dynamicDowncast<RenderBoxModelObject>(renderer.get()))
            result.offset.move(-boxModel->borderLeft(), -boxModel->borderTop());

        float scaleFactor = 1 / documentToAbsoluteScaleFactor;
        if (scaleFactor != 1.0f)
            result.offset.scale(scaleFactor);
    }

    // Adjust layerLocation to be relative to the layer.
    // FIXME: event.layerX and event.layerY are poorly defined,
    // and probably don't always correspond to RenderLayer offsets.
    // https://bugs.webkit.org/show_bug.cgi?id=21868
    RefPtr node = WTF::move(targetNode);
    while (node && !node->renderer())
        node = node->parentNode();

    if (node) {
        CheckedPtr layer = node->renderer()->enclosingLayer();
        while (layer && !layer->isSelfPaintingLayer())
            layer = layer->parent();

        if (layer) {
            // Start with absoluteLocation which is already in absolute coordinates
            // (has zoom factor applied via documentToAbsoluteScaleFactor).
            auto layerLocationInAbsoluteCoords = absoluteLocation;

            // Convert layer position to absolute coordinates accounting for transforms.
            auto layerAbsolutePosition = layer->renderer().localToAbsolute(FloatPoint(), MapCoordinatesMode::UseTransforms);

            // Subtract the layer's absolute position from the mouse absolute position.
            layerLocationInAbsoluteCoords.moveBy(-layerAbsolutePosition);

            // Scale back to page coordinates (remove zoom factor).
            auto inverseScaleFactor = 1 / documentToAbsoluteScaleFactor;
            result.layer = LayoutPoint(layerLocationInAbsoluteCoords.scaled(inverseScaleFactor));
        }
    }

    return result;
}

// MARK: Coordinate mapping through the node's own renderer (Node::convertToPage/convertFromPage and the form-control callers).

FloatPoint RenderDOMServices::absoluteToLocal(const Node& node, const DoublePoint& absolutePoint, CoordinateTransforms transforms)
{
    CheckedPtr renderer = node.renderer();
    if (!renderer)
        return FloatPoint { absolutePoint };
    if (transforms == CoordinateTransforms::Use)
        return renderer->absoluteToLocal(absolutePoint, MapCoordinatesMode::UseTransforms);
    return renderer->absoluteToLocal(absolutePoint);
}

FloatPoint RenderDOMServices::localToAbsolute(const Node& node, const FloatPoint& localPoint, CoordinateTransforms transforms)
{
    CheckedPtr renderer = node.renderer();
    if (!renderer)
        return localPoint;
    if (transforms == CoordinateTransforms::Use)
        return renderer->localToAbsolute(localPoint, MapCoordinatesMode::UseTransforms);
    return renderer->localToAbsolute(localPoint);
}

// G3 D1/O6: explicit registration (no static initialiser), called from registerEngineDOMLayers(). The document update
// driver is the style composer's: it registers it itself (StyleCompose::registerUpdateDriver(), from the composition root).
void registerRenderLayer()
{
    auto& services = RenderDOMServices::singleton();
    if (auto& layer = DOMLayerRegistry::render(); &layer != &services)
        services.m_layerBefore = &layer;
    DOMLayerRegistry::registerRenderLayer(services);
}


bool RenderDOMServices::resizeObservationSizes(Element& element, LayoutSize& content, LayoutSize& logicalContent, LayoutSize& border)
{
    if (CheckedPtr box = element.renderBox()) {
        if (box->isSkippedContent())
            return false;
        content = Style::adjustLayoutSizeForAbsoluteZoom(box->contentBoxSize(), *box);
        logicalContent = Style::adjustLayoutSizeForAbsoluteZoom(box->contentBoxLogicalSize(), *box);
        border = Style::adjustLayoutSizeForAbsoluteZoom(box->logicalSize(), *box);
    }
    return true;
}

LayoutPoint RenderDOMServices::resizeObservationLocation(Element& element)
{
    if (!element.isSVGElement()) {
        if (CheckedPtr box = element.renderBox())
            return LayoutPoint(box->paddingLeft(), box->paddingTop());
    }
    return { };
}

void RenderDOMServices::dumpResizeObservationTarget(TextStream& stream, Element& element)
{
    if (CheckedPtr box = element.renderBox())
        stream.dumpProperty("target box"_s, box);
}

bool RenderDOMServices::isBlockRenderer(const Node& node)
{
    auto* renderer = dynamicDowncast<RenderElement>(node.renderer());
    return renderer && renderer->style().display().isBlockType();
}

bool RenderDOMServices::isVisibleTextRenderer(const Node& node)
{
    auto* renderer = dynamicDowncast<RenderText>(node.renderer());
    return renderer && renderer->style().visibility() == Visibility::Visible;
}

bool RenderDOMServices::isReplacedRenderer(const Node& node)
{
    return is<RenderReplaced>(node.renderer());
}

FloatRect RenderDOMServices::clippedOverflowRectForRepaint(const Node& node)
{
    if (CheckedPtr renderer = node.renderer())
        return renderer->absoluteClippedOverflowRectForRepaint();
    return { };
}

Vector<FloatRect> RenderDOMServices::markerRects(Node& node, const SimpleRange& range)
{
    ASSERT(!node.document().frameView() || !node.document().frameView()->needsLayout());
    UNUSED_PARAM(node);
    return boundingBoxes(RenderObject::absoluteTextQuads(range, RenderObject::BoundingRectBehavior::UseSelectionHeight));
}

void RenderDOMServices::updateMainFrameLayoutForMarkers(Document& document)
{
    RefPtr host = document.host();
    RefPtr localMainFrame = host ? host->mainFrameDocument() : nullptr;
    if (!localMainFrame)
        return;
    if (RefPtr mainFrameView = localMainFrame->frameView())
        mainFrameView->host().updateLayoutAndStyleIfNeededRecursive();
}

namespace {
class RenderDocumentMarkerFrame final : public DocumentMarkerFrame {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(RenderDocumentMarkerFrame);
public:
    RenderDocumentMarkerFrame(DocumentHost& host, LocalFrameViewBase& view)
        : m_host(host), m_view(view) { }
    bool isSubframe() const final { return !m_host->isMainFrame(); }
    IntRect clipRect() const final { return m_view->windowToContents(m_view->windowClipRect()); }
private:
    Ref<DocumentHost> m_host;
    Ref<LocalFrameViewBase> m_view;
};
}

std::unique_ptr<DocumentMarkerFrame> RenderDOMServices::markerFrame(Document& document)
{
    RefPtr host = document.boundHost();
    if (!host)
        return nullptr;
    RefPtr view = host->frameView();
    if (!view)
        return nullptr;
    return makeUnique<RenderDocumentMarkerFrame>(*host, *view);
}

IntRect RenderDOMServices::imageOverlayContainerRect(HTMLElement& element)
{
    CheckedPtr renderer = dynamicDowncast<RenderImage>(element.renderer());
    if (!renderer)
        return { };
    if (!renderer->opacity())
        return { 0, 0, element.offsetWidth(), element.offsetHeight() };
    return enclosingIntRect(renderer->replacedContentRect());
}

} // namespace WebCore
