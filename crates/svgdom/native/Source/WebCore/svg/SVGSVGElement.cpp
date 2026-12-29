/*
 * Copyright (C) 2004, 2005, 2006, 2019 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006, 2007, 2008, 2010 Rob Buis <buis@kde.org>
 * Copyright (C) 2007-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2015-2022 Google Inc. All rights reserved.
 * Copyright (C) 2014 Adobe Systems Incorporated. All rights reserved.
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
#include "SVGSVGElement.h"

#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMMatrix2DInit.h"
#include "DOMRenderLayer.h"
#include "DOMSVGLayers.h"
#include "DocumentEditing.h"
#include "DocumentHost.h"
#include "ElementIterator.h"
#include "ElementRendererKind.h"
#include "EventNames.h"
#include "LegacyRenderSVGResource.h"
#include "LegacyRenderSVGRoot.h"
#include "LegacyRenderSVGViewportContainer.h"
#include "LocalFrameViewBase.h"
#include "NodeName.h"
#include "RenderBoxInlines.h"
#include "RenderObjectInlines.h"
#include "RenderReplaced.h"
#include "RenderSVGRoot.h"
#include "RenderSVGViewportContainer.h"
#include "RenderView.h"
#include "RenderWidget.h"
#include "SMILTimeContainer.h"
#include "SVGAngle.h"
#include "SVGDocumentExtensions.h"
#include "SVGElementTypeHelpers.h"
#include "SVGLength.h"
#include "SVGMatrix.h"
#include "SVGNumber.h"
#include "SVGParsingError.h"
#include "SVGPoint.h"
#include "SVGRect.h"
#include "SVGTransform.h"
#include "SVGViewElement.h"
#include "SVGViewSpec.h"
#include "Settings.h"
#include "StaticNodeList.h"
#include "StyleEnvironment.h"
#include "TransformState.h"
#include "TreeScopeInlines.h"
#include "TypedElementDescendantIteratorInlines.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringToIntegerConversion.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(SVGSVGElement);

inline SVGSVGElement::SVGSVGElement(const QualifiedName& tagName, Document& document)
    : SVGGraphicsElement(tagName, document, makeUniqueRef<PropertyRegistry>(*this), TypeFlag::HasDidMoveToNewDocument)
    , SVGFitToViewBox(this)
    , m_timeContainer(SMILTimeContainer::create(*this))
{
    ASSERT(hasTagName(SVGNames::svgTag));
    document.registerForDocumentSuspensionCallbacks(*this);

    static bool didRegistration = false;
    if (!didRegistration) [[unlikely]] {
        didRegistration = true;
        PropertyRegistry::registerProperty<SVGNames::xAttr, &SVGSVGElement::m_x>();
        PropertyRegistry::registerProperty<SVGNames::yAttr, &SVGSVGElement::m_y>();
        PropertyRegistry::registerProperty<SVGNames::widthAttr, &SVGSVGElement::m_width>();
        PropertyRegistry::registerProperty<SVGNames::heightAttr, &SVGSVGElement::m_height>();
    }
}

Ref<SVGSVGElement> SVGSVGElement::create(const QualifiedName& tagName, Document& document)
{
    return adoptRef(*new SVGSVGElement(tagName, document));
}

Ref<SVGSVGElement> SVGSVGElement::create(Document& document)
{
    return create(SVGNames::svgTag, document);
}

SVGSVGElement::~SVGSVGElement()
{
    if (RefPtr viewSpec = m_viewSpec)
        viewSpec->resetContextElement();
    Ref<Document> document = this->document();
    document->unregisterForDocumentSuspensionCallbacks(*this);
    protect(document->svgExtensions())->removeTimeContainer(*this);
}

void SVGSVGElement::didMoveToNewDocument(Document& oldDocument, Document& newDocument)
{
    oldDocument.unregisterForDocumentSuspensionCallbacks(*this);
    protect(document())->registerForDocumentSuspensionCallbacks(*this);
    SVGGraphicsElement::didMoveToNewDocument(oldDocument, newDocument);
}

SVGViewSpec& SVGSVGElement::currentView()
{
    if (!m_viewSpec)
        m_viewSpec = SVGViewSpec::create(*this);
    return *m_viewSpec;
}

RefPtr<DocumentHost> SVGSVGElement::hostForCurrentScale() const
{
    // Only the root of a standalone SVG document scales the page. Any other outermost <svg> scales its own drawing.
    if (!isConnected() || !isOutermostSVGSVGElement() || document().documentElement() != this)
        return nullptr;
    RefPtr host = document().boundHost();
    return host && host->isMainFrame() ? host : nullptr;
}

float SVGSVGElement::currentScale() const
{
    if (auto host = hostForCurrentScale())
        return host->styleEnvironment().pageZoomFactor();
    return isOutermostSVGSVGElement() ? m_currentScale : 1;
}

void SVGSVGElement::setCurrentScale(float scale)
{
    ASSERT(std::isfinite(scale));
    if (auto host = hostForCurrentScale()) {
        host->setPageZoomFactor(scale);
        return;
    }
    // SVG 2, "Interface SVGSVGElement": setting it on an <svg> inside another one has no effect.
    if (!isOutermostSVGSVGElement() || m_currentScale == scale)
        return;
    m_currentScale = scale;
    updateCurrentTranslate();
}

// SVG 2, "Interface SVGSVGElement": the translation of an <svg> inside another one is (0, 0) and cannot be changed.
class ReadOnlySVGPoint final : public SVGPoint {
public:
    static Ref<SVGPoint> create() { return adoptRef(*new ReadOnlySVGPoint); }

private:
    ReadOnlySVGPoint()
        : SVGPoint(nullptr, SVGPropertyAccess::ReadOnly)
    {
    }
};

SVGPoint& SVGSVGElement::currentTranslate()
{
    if (isOutermostSVGSVGElement())
        return m_currentTranslate;
    if (!m_translateOfNestedElement)
        m_translateOfNestedElement = ReadOnlySVGPoint::create();
    return *m_translateOfNestedElement;
}

void SVGSVGElement::setCurrentTranslate(const FloatPoint& translation)
{
    if (m_currentTranslate->value() == translation)
        return;
    m_currentTranslate->setValue(translation);
    updateCurrentTranslate();
}

void SVGSVGElement::updateCurrentTranslate()
{
    if (!renderer())
        return;

    if (document().settings().layerBasedSVGEngineEnabled())
        DOMLayerRegistry::render().svg().svgRootUpdate(*this, DOMSVGRenderLayer::RootUpdate::LayerBasedViewportTransformFlags);

    // TODO: [LBSE] Avoid relayout upon transform changes (not possible in legacy, but should be in LBSE).
    updateSVGRendererForElementChange();
}

void SVGSVGElement::attributeChanged(const QualifiedName& name, const AtomString& oldValue, const AtomString& newValue, AttributeModificationReason attributeModificationReason)
{
    auto parseError = SVGParsingError::None;

    switch (name.nodeName()) {
    case AttributeNames::xAttr:
        Ref { m_x }->setBaseValInternal(SVGLengthValue::construct(SVGLengthMode::Width, newValue, parseError));
        break;
    case AttributeNames::yAttr:
        Ref { m_y }->setBaseValInternal(SVGLengthValue::construct(SVGLengthMode::Height, newValue, parseError));
        break;
    case AttributeNames::widthAttr:
        Ref { m_width }->setBaseValInternal(SVGLengthValue::construct(SVGLengthMode::Width, newValue, parseError, SVGLengthNegativeValuesMode::Forbid, "100%"_s));
        break;
    case AttributeNames::heightAttr:
        Ref { m_height }->setBaseValInternal(SVGLengthValue::construct(SVGLengthMode::Height, newValue, parseError, SVGLengthNegativeValuesMode::Forbid, "100%"_s));
        break;
    default:
        break;
    }
    reportAttributeParsingError(parseError, name, newValue);

    SVGFitToViewBox::parseAttribute(name, newValue);
    SVGZoomAndPan::parseAttribute(*this, name, newValue);
    SVGGraphicsElement::attributeChanged(name, oldValue, newValue, attributeModificationReason);
}

bool SVGSVGElement::hasPresentationalHintsForAttribute(const QualifiedName& name) const
{
    return name == SVGNames::transformAttr || SVGGraphicsElement::hasPresentationalHintsForAttribute(name);
}

void SVGSVGElement::collectPresentationalHintsForAttribute(const QualifiedName& name, const AtomString& value, MutableStyleProperties& style)
{
    // SVG 2 makes 'transform' a presentation attribute. On an outermost <svg> it transforms the CSS box, so it has to be
    // style. The attribute's grammar is not that of the property (no units, "rotate(a x y)"), hence the matrix.
    if (name == SVGNames::transformAttr) {
        if (auto matrix = transform().isEmpty() ? std::nullopt : transform().concatenate()) {
            addPropertyToPresentationalHintStyle(style, CSSPropertyTransform, makeString("matrix("_s, matrix->a(), ',', matrix->b(), ',',
                matrix->c(), ',', matrix->d(), ',', matrix->e(), ',', matrix->f(), ')'));
        }
        return;
    }
    SVGGraphicsElement::collectPresentationalHintsForAttribute(name, value, style);
}

void SVGSVGElement::svgAttributeChanged(const QualifiedName& attrName)
{
    if (attrName == SVGNames::transformAttr)
        setPresentationalHintStyleIsDirty();

    if (PropertyRegistry::isKnownAttribute(attrName)) {
        InstanceInvalidationGuard guard(*this);
        setPresentationalHintStyleIsDirty();

        if (attrName == SVGNames::widthAttr || attrName == SVGNames::heightAttr)
            DOMLayerRegistry::render().svg().svgRootUpdate(*this, DOMSVGRenderLayer::RootUpdate::EmbeddedSizeAttribute);
        invalidateResourceImageBuffersIfNeeded();
        updateSVGRendererForElementChange();
        return;
    }

    if (SVGFitToViewBox::isKnownAttribute(attrName)) {
        if (document().settings().layerBasedSVGEngineEnabled()) {
            DOMLayerRegistry::render().svg().svgRootUpdate(*this, DOMSVGRenderLayer::RootUpdate::LayerBasedViewBox);

            // TODO: [LBSE] Avoid relayout upon transform changes (not possible in legacy, but should be in LBSE).
            updateSVGRendererForElementChange();
        } else {
            DOMLayerRegistry::render().svg().svgRootUpdate(*this, DOMSVGRenderLayer::RootUpdate::LegacyViewBox);

            invalidateResourceImageBuffersIfNeeded();
            updateSVGRendererForElementChange();
        }

        DOMLayerRegistry::render().svg().svgRootUpdate(*this, DOMSVGRenderLayer::RootUpdate::EmbeddedViewBox);
        return;
    }

    SVGGraphicsElement::svgAttributeChanged(attrName);
}

Ref<NodeList> SVGSVGElement::collectIntersectionOrEnclosureList(SVGRect& rect, SVGElement* referenceElement, bool (*checkFunction)(SVGElement&, SVGRect&))
{
    Vector<Ref<Element>> elements;
    for (Ref element : descendantsOfType<SVGElement>(referenceElement ? *referenceElement : *this)) {
        if (checkFunction(element, rect))
            elements.append(WTF::move(element));
    }
    return StaticElementList::create(WTF::move(elements));
}

static bool checkIntersectionWithoutUpdatingLayout(SVGElement& element, SVGRect& rect)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return RenderSVGModelObject::checkIntersection(protect(element.renderer()).get(), rect.value());
    return LegacyRenderSVGModelObject::checkIntersection(protect(element.renderer()).get(), rect.value());
}
    
static bool checkEnclosureWithoutUpdatingLayout(SVGElement& element, SVGRect& rect)
{
    if (element.document().settings().layerBasedSVGEngineEnabled())
        return RenderSVGModelObject::checkEnclosure(protect(element.renderer()).get(), rect.value());
    return LegacyRenderSVGModelObject::checkEnclosure(protect(element.renderer()).get(), rect.value());
}

Ref<NodeList> SVGSVGElement::getIntersectionList(SVGRect& rect, SVGElement* referenceElement)
{
    protect(document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, this);
    return collectIntersectionOrEnclosureList(rect, referenceElement, checkIntersectionWithoutUpdatingLayout);
}

Ref<NodeList> SVGSVGElement::getEnclosureList(SVGRect& rect, SVGElement* referenceElement)
{
    protect(document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, this);
    return collectIntersectionOrEnclosureList(rect, referenceElement, checkEnclosureWithoutUpdatingLayout);
}

bool SVGSVGElement::checkIntersection(Ref<SVGElement>&& element, SVGRect& rect)
{
    protect(element->document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, element.ptr());
    return checkIntersectionWithoutUpdatingLayout(element, rect);
}

bool SVGSVGElement::checkEnclosure(Ref<SVGElement>&& element, SVGRect& rect)
{
    protect(element->document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, element.ptr());
    return checkEnclosureWithoutUpdatingLayout(element, rect);
}

void SVGSVGElement::deselectAll()
{
    // Protect the bound frame across selection callbacks, including during page detachment.
    if (RefPtr host = document().boundHost())
        document().editing().clearSelection();
}

Ref<SVGNumber> SVGSVGElement::createSVGNumber()
{
    return SVGNumber::create();
}

Ref<SVGLength> SVGSVGElement::createSVGLength()
{
    return SVGLength::create();
}

Ref<SVGAngle> SVGSVGElement::createSVGAngle()
{
    return SVGAngle::create();
}

Ref<SVGPoint> SVGSVGElement::createSVGPoint()
{
    return SVGPoint::create();
}

Ref<SVGMatrix> SVGSVGElement::createSVGMatrix()
{
    return SVGMatrix::create();
}

Ref<SVGRect> SVGSVGElement::createSVGRect()
{
    return SVGRect::create();
}

Ref<SVGTransform> SVGSVGElement::createSVGTransform()
{
    return SVGTransform::create(SVGTransformValue::SVG_TRANSFORM_MATRIX);
}

Ref<SVGTransform> SVGSVGElement::createSVGTransformFromMatrix(DOMMatrix2DInit&& matrixInit)
{
    AffineTransform transform;
    if (matrixInit.a)
        transform.setA(*matrixInit.a);
    if (matrixInit.b)
        transform.setB(*matrixInit.b);
    if (matrixInit.c)
        transform.setC(*matrixInit.c);
    if (matrixInit.d)
        transform.setD(*matrixInit.d);
    if (matrixInit.e)
        transform.setE(*matrixInit.e);
    if (matrixInit.f)
        transform.setF(*matrixInit.f);
    return SVGTransform::create(transform);
}

AffineTransform SVGSVGElement::localCoordinateSpaceTransform(CTMScope mode) const
{
    AffineTransform viewBoxTransform;
    if (!viewBox().isEmpty()) {
        FloatSize size = currentViewportSizeExcludingZoom();
        viewBoxTransform = viewBoxToViewTransform(size.width(), size.height());
    }

    if (document().settings().layerBasedSVGEngineEnabled()) {
        // LBSE only uses this code path for operation on "detached" elements (no renderer).
        AffineTransform transform;
        if (!isOutermostSVGSVGElement()) {
            SVGLengthContext lengthContext(this);
            transform.translate(x().value(lengthContext), y().value(lengthContext));
        }

        if (viewBoxTransform.isIdentity())
            return transform;
        return transform.multiply(viewBoxTransform);
    }

    AffineTransform transform;
    if (!isOutermostSVGSVGElement()) {
        SVGLengthContext lengthContext(this);
        transform = animatedLocalTransform();
        transform.translate(x().value(lengthContext), y().value(lengthContext));
    } else if (mode == CTMScope::ScreenScope)
        transform = DOMLayerRegistry::render().svg().screenScopeTransform(*this, viewBoxTransform);

    return transform.multiply(viewBoxTransform);
}

bool SVGSVGElement::rendererIsNeeded(const Style::ComputedStyle& style)
{
    if (!isValid())
        return false;
    // FIXME: We should respect display: none on the documentElement svg element
    // but many things in FrameView and SVGImage depend on the LegacyRenderSVGRoot when
    // they should instead depend on the RenderView.
    // https://bugs.webkit.org/show_bug.cgi?id=103493
    if (document().documentElement() == this)
        return true;
    return StyledElement::rendererIsNeeded(style);
}

ElementRendererKind SVGSVGElement::rendererKind() const
{
    return ElementRendererKind::SVGSVGElement;
}

bool SVGSVGElement::isReplaced(const Style::ComputedStyle*) const
{
    return isOutermostSVGSVGElement();
}

Node::NeedsPostConnectionSteps SVGSVGElement::insertionSteps(InsertionType insertionType, ContainerNode& parentOfInsertedTree)
{
    if (insertionType.connectedToDocument) {
        Ref document = this->document();
        CheckedRef svgExtensions = document->svgExtensions();
        svgExtensions->addTimeContainer(*this);
        if (!svgExtensions->areAnimationsPaused())
            unpauseAnimations();

        // Animations are started at the end of document parsing and after firing the load event,
        // but if we miss that train (deferred programmatic element insertion for example) we need
        // to initialize the time container here.
        if (!document->parsing() && !document->processingLoadEvent() && document->loadEventFinished())
            m_timeContainer->begin();
    }
    return SVGGraphicsElement::insertionSteps(insertionType, parentOfInsertedTree);
}

void SVGSVGElement::removingSteps(RemovalType removalType, ContainerNode& oldParentOfRemovedTree)
{
    if (removalType.disconnectedFromDocument) {
        Ref<Document> document = this->document();
        protect(document->svgExtensions())->removeTimeContainer(*this);
        pauseAnimations();
    }
    SVGGraphicsElement::removingSteps(removalType, oldParentOfRemovedTree);
}

void SVGSVGElement::pauseAnimations()
{
    Ref timeContainer = m_timeContainer;
    if (!timeContainer->isPaused())
        timeContainer->pause();
}

void SVGSVGElement::unpauseAnimations()
{
    Ref timeContainer = m_timeContainer;
    if (timeContainer->isPaused())
        timeContainer->resume();
}

bool SVGSVGElement::resumePausedAnimationsIfNeeded(const IntRect& visibleRect)
{
    auto* pageHost = document().pageHost();
    bool animationEnabled = pageHost ? pageHost->styleEnvironment().imageAnimationEnabled() : true;
    if (!animationEnabled || !renderer() || !renderer()->isVisibleInDocumentRect(visibleRect))
        return false;

    unpauseAnimations();
    return true;
}

bool SVGSVGElement::animationsPaused() const
{
    return timeContainer().isPaused();
}

bool SVGSVGElement::hasActiveAnimation() const
{
    return timeContainer().isActive();
}

float SVGSVGElement::getCurrentTime() const
{
    return narrowPrecisionToFloat(protect(timeContainer())->elapsed().value());
}

void SVGSVGElement::setCurrentTime(float seconds)
{
    ASSERT(std::isfinite(seconds));
    protect(timeContainer())->setElapsed(std::max(seconds, 0.0f));
}

bool SVGSVGElement::selfHasRelativeLengths() const
{
    return x().isRelative()
        || y().isRelative()
        || width().isRelative()
        || height().isRelative()
        || hasAttribute(SVGNames::viewBoxAttr);
}

bool SVGSVGElement::hasTransformRelatedAttributes() const
{
    if (SVGGraphicsElement::hasTransformRelatedAttributes())
        return true;

    // 'x' / 'y' / 'viewBox' lead to a non-identity supplementalLayerTransform in RenderSVGViewportContainer
    return (hasAttribute(SVGNames::xAttr) || hasAttribute(SVGNames::yAttr)) || (hasAttribute(SVGNames::viewBoxAttr) && !hasEmptyViewBox());
}

static bool isEmbeddedThroughSVGImage(const SVGSVGElement& element)
{
    auto* pageHost = element.document().pageHost();
    return element.document().documentElement() == &element && pageHost && pageHost->isSVGImageDocument();
}

bool SVGSVGElement::hasEmptyViewBox() const
{
    if (m_useCurrentView && m_viewSpec)
        return m_viewSpec->hasEmptyViewBox();
    return SVGFitToViewBox::hasEmptyViewBox();
}

FloatRect SVGSVGElement::currentViewBoxRect() const
{
    if (m_useCurrentView && m_viewSpec && m_viewSpec->hasValidViewBox())
        return m_viewSpec->viewBox();

    auto viewBox = this->viewBox();
    if (!viewBox.isEmpty())
        return viewBox;

    if (!isEmbeddedThroughSVGImage(*this))
        return { };

    // If no viewBox is specified but non-relative width/height values, then we
    // should always synthesize a viewBox if we're embedded through a SVGImage.
    return { 0, 0, intrinsicWidth(), intrinsicHeight() };
}

FloatSize SVGSVGElement::currentViewportSizeExcludingZoom() const
{
    // The cache is only flushed from the LBSE renderers (RenderSVGRoot / RenderSVGViewportContainer),
    // so only serve cached values when LBSE is active. The legacy engine always recomputes.
    if (!document().settings().layerBasedSVGEngineEnabled())
        return computeCurrentViewportSizeExcludingZoom();

    if (!m_cachedViewportSizeExcludingZoom)
        m_cachedViewportSizeExcludingZoom = computeCurrentViewportSizeExcludingZoom();
    return *m_cachedViewportSizeExcludingZoom;
}

FloatSize SVGSVGElement::computeCurrentViewportSizeExcludingZoom() const
{
    auto measured = DOMLayerRegistry::render().svg().rootViewportSizeExcludingZoom(*this);
    if (measured.status == DOMSVGRenderLayer::RootViewportSize::Status::UnknownRenderer)
        return { };
    FloatSize viewportSize = measured.size;

    if (!viewportSize.isEmpty())
        return viewportSize;

    // A percentage has nothing to refer to without a layout, but the other side can still be known.
    return { hasIntrinsicWidth() ? intrinsicWidth() : 0, hasIntrinsicHeight() ? intrinsicHeight() : 0 };
}

bool SVGSVGElement::hasIntrinsicWidth() const
{
    return width().lengthType() != SVGLengthType::Percentage;
}

bool SVGSVGElement::hasIntrinsicHeight() const
{
    return height().lengthType() != SVGLengthType::Percentage;
}

float SVGSVGElement::intrinsicWidth() const
{
    if (width().lengthType() == SVGLengthType::Percentage)
        return 0;

    SVGLengthContext lengthContext(this);
    return width().value(lengthContext);
}

float SVGSVGElement::intrinsicHeight() const
{
    if (height().lengthType() == SVGLengthType::Percentage)
        return 0;

    SVGLengthContext lengthContext(this);
    return height().value(lengthContext);
}

bool SVGSVGElement::hasIntrinsicDimensions() const
{
    if (hasIntrinsicWidth() && hasIntrinsicHeight())
        return true;
    return !currentViewBoxRect().isEmpty();
}

AffineTransform SVGSVGElement::viewBoxToViewTransform(float viewWidth, float viewHeight) const
{
    if (!m_useCurrentView || !m_viewSpec) {
        auto currentViewBox = currentViewBoxRect();

        // If we synthesized a viewBox (no explicit viewBox but embedded through SVGImage),
        // we should also synthesize preserveAspectRatio="none" to allow stretching.
        if (viewBox().isEmpty() && !currentViewBox.isEmpty() && isEmbeddedThroughSVGImage(*this)) {
            auto preserveAspectRatio = SVGPreserveAspectRatioValue(SVGPreserveAspectRatioValue::SVG_PRESERVEASPECTRATIO_NONE, SVGPreserveAspectRatioValue::SVG_MEETORSLICE_MEET);
            return SVGFitToViewBox::viewBoxToViewTransform(currentViewBox, preserveAspectRatio, viewWidth, viewHeight);
        }

        return SVGFitToViewBox::viewBoxToViewTransform(currentViewBox, preserveAspectRatio(), viewWidth, viewHeight);
    }

    RefPtr viewSpec = m_viewSpec;
    AffineTransform transform = SVGFitToViewBox::viewBoxToViewTransform(currentViewBoxRect(), viewSpec->preserveAspectRatio(), viewWidth, viewHeight);
    transform *= protect(viewSpec->transform())->concatenate().value_or(identity);
    return transform;
}

RefPtr<SVGViewElement> SVGSVGElement::findViewAnchor(StringView fragmentIdentifier) const
{
    return dynamicDowncast<SVGViewElement>(protect(document())->findAnchor(fragmentIdentifier));
}

SVGSVGElement* SVGSVGElement::findRootAnchor(const SVGViewElement* viewElement) const
{
    if (!viewElement)
        return nullptr;

    auto& document = viewElement->document();
    return dynamicDowncast<SVGSVGElement>(document.documentElement());
}

SVGSVGElement* SVGSVGElement::findRootAnchor(StringView fragmentIdentifier) const
{
    if (RefPtr viewElement = findViewAnchor(fragmentIdentifier))
        return findRootAnchor(viewElement.get());
    return nullptr;
}

bool SVGSVGElement::scrollToFragment(StringView fragmentIdentifier)
{
    CheckedPtr renderer = downcast<RenderLayerModelObject>(this->renderer());

    RefPtr view = m_viewSpec;
    if (view)
        view->reset();

    bool hadUseCurrentView = m_useCurrentView;
    m_useCurrentView = false;

    auto invalidateView = [&](RenderElement& renderer) {
        if (renderer.document().settings().layerBasedSVGEngineEnabled()) {
            if (CheckedPtr svgRoot = dynamicDowncast<RenderSVGRoot>(renderer)) {
                ASSERT(svgRoot->viewportContainer());
                protect(svgRoot->viewportContainer())->updateHasSVGTransformFlags();
            }
            updateSVGRendererForElementChange();
            return;
        }

        LegacyRenderSVGResource::markForLayoutAndParentResourceInvalidation(renderer);
    };

    if (fragmentIdentifier.startsWith("svgView("_s)) {
        if (!view)
            view = currentView(); // Create the SVGViewSpec.
        // What the specification leaves out keeps the value of the element's own attribute.
        setCurrentViewToOwnAttributes();
        if (view->parseViewSpec(fragmentIdentifier))
            m_useCurrentView = true;
        else
            view->reset();
        if (renderer && (hadUseCurrentView || m_useCurrentView))
            invalidateView(*renderer);
        return m_useCurrentView;
    }

    // Spec: If the SVG fragment identifier addresses a "view" element within an SVG document (e.g., MyDrawing.svg#MyView)
    // then the root 'svg' element is displayed in the SVG viewport.
    // Any view specification attributes included on the given "view" element override the corresponding view specification
    // attributes on the root 'svg' element.
    if (RefPtr viewElement = findViewAnchor(fragmentIdentifier)) {
        if (RefPtr rootElement = findRootAnchor(viewElement.get())) {
            if (rootElement->m_currentViewElement) {
                ASSERT(rootElement->m_currentViewElement->targetElement() == rootElement);

                // If the viewElement has changed, remove the link from the SVGViewElement to the previously selected SVGSVGElement.
                if (rootElement->m_currentViewElement != viewElement)
                    protect(rootElement->m_currentViewElement)->resetTargetElement();
            }

            if (rootElement->m_currentViewElement != viewElement) {
                rootElement->m_currentViewElement = viewElement;
                protect(rootElement->m_currentViewElement)->setTargetElement(*rootElement);
            }

            rootElement->inheritViewAttributes(*viewElement);
            if (CheckedPtr renderer = rootElement->renderer())
                invalidateView(*renderer);
            m_currentViewFragmentIdentifier = fragmentIdentifier.toString();
            return true;
        }
    }

    if (setCurrentViewToSpatialFragment(fragmentIdentifier)) {
        if (renderer)
            invalidateView(*renderer);
        return true;
    }

    // FIXME: We need to decide which <svg> to focus on, and zoom to it.
    // FIXME: We need to actually "highlight" the viewTarget(s).
    return false;
}

void SVGSVGElement::resetScrollAnchor()
{
    if (!m_useCurrentView && m_currentViewFragmentIdentifier.isEmpty())
        return;

    if (RefPtr viewSpec = m_viewSpec)
        viewSpec->reset();

    if (!m_currentViewFragmentIdentifier.isEmpty()) {
        if (RefPtr rootElement = findRootAnchor(m_currentViewFragmentIdentifier)) {
            rootElement->setCurrentViewToOwnAttributes();
            m_currentViewFragmentIdentifier = { };
        }
    }

    m_useCurrentView = false;

    CheckedPtr renderer = this->renderer();
    if (!renderer)
        return;

    if (document().settings().layerBasedSVGEngineEnabled()) {
        renderer->repaint();
        return;
    }

    LegacyRenderSVGResource::markForLayoutAndParentResourceInvalidation(*renderer);
}

void SVGSVGElement::setCurrentViewToOwnAttributes()
{
    Ref view = currentView();
    if (hasValidViewBox())
        view->setViewBox(viewBox());
    else
        view->resetViewBox();
    view->setPreserveAspectRatio(preserveAspectRatio());
    view->setZoomAndPan(zoomAndPan());
}

void SVGSVGElement::inheritViewAttributes(const SVGViewElement& viewElement)
{
    setCurrentViewToOwnAttributes();
    m_useCurrentView = true;

    Ref view = currentView();
    // An invalid viewBox counts as not specified.
    if (viewElement.hasValidViewBox())
        view->setViewBox(viewElement.viewBox());
    if (viewElement.hasAttribute(SVGNames::preserveAspectRatioAttr))
        view->setPreserveAspectRatio(viewElement.preserveAspectRatio());
    if (viewElement.hasAttribute(SVGNames::zoomAndPanAttr))
        view->setZoomAndPan(viewElement.zoomAndPan());
}

struct SpatialFragment {
    FloatRect rect;
    bool isPercentage { false };
};

// Parses the value of "xywh=" (Media Fragments URI 1.0, "Spatial Dimension"): four whole numbers after an optional "pixel:" or
// "percent:".
static std::optional<SpatialFragment> parseSpatialFragment(StringView value)
{
    SpatialFragment fragment;
    if (value.startsWith("percent:"_s)) {
        fragment.isPercentage = true;
        value = value.substring(8);
    } else if (value.startsWith("pixel:"_s))
        value = value.substring(6);

    std::array<float, 4> numbers;
    size_t count = 0;
    for (auto part : value.splitAllowingEmptyEntries(',')) {
        auto number = part.containsOnly<isASCIIDigit>() ? parseInteger<unsigned>(part) : std::nullopt;
        if (count == numbers.size() || !number)
            return std::nullopt;
        numbers[count++] = *number;
    }
    if (count != numbers.size() || !numbers[2] || !numbers[3])
        return std::nullopt;

    fragment.rect = { numbers[0], numbers[1], numbers[2], numbers[3] };
    return fragment;
}

FloatSize SVGSVGElement::naturalSizeForMediaFragment() const
{
    auto viewBoxSize = hasValidViewBox() ? viewBox().size() : FloatSize { };
    if (hasIntrinsicWidth() && hasIntrinsicHeight())
        return { intrinsicWidth(), intrinsicHeight() };
    // The viewBox gives the ratio when one of the two lengths is missing, and the size when both are.
    if (!viewBoxSize.isEmpty()) {
        if (hasIntrinsicWidth())
            return { intrinsicWidth(), intrinsicWidth() * viewBoxSize.height() / viewBoxSize.width() };
        if (hasIntrinsicHeight())
            return { intrinsicHeight() * viewBoxSize.width() / viewBoxSize.height(), intrinsicHeight() };
        return viewBoxSize;
    }
    // The size CSS gives a replaced element that has none.
    return { hasIntrinsicWidth() ? intrinsicWidth() : 300, hasIntrinsicHeight() ? intrinsicHeight() : 150 };
}

// SVG 2, "SVG fragment identifiers": "#xywh=x,y,width,height" shows that rectangle of the image. The last valid one counts.
bool SVGSVGElement::setCurrentViewToSpatialFragment(StringView fragmentIdentifier)
{
    std::optional<SpatialFragment> fragment;
    for (auto part : fragmentIdentifier.split('&')) {
        if (!part.startsWith("xywh="_s))
            continue;
        if (auto parsed = parseSpatialFragment(part.substring(5)))
            fragment = parsed;
    }
    if (!fragment)
        return false;

    auto naturalSize = naturalSizeForMediaFragment();
    auto rect = fragment->rect;
    if (fragment->isPercentage)
        rect.scale(naturalSize.width() / 100, naturalSize.height() / 100);
    rect.intersect({ { }, naturalSize });
    if (rect.isEmpty())
        return false;

    // The rectangle is in pixels of the image; the view needs it in the user units of the element's content.
    auto imageToUserUnits = SVGFitToViewBox::viewBoxToViewTransform(hasValidViewBox() ? viewBox() : FloatRect { }, preserveAspectRatio(), naturalSize.width(), naturalSize.height()).inverse();
    if (!imageToUserUnits)
        return false;

    Ref view = currentView();
    view->reset();
    view->setViewBox(imageToUserUnits->mapRect(rect));
    m_useCurrentView = true;
    return true;
}

void SVGSVGElement::prepareForDocumentSuspension()
{
    pauseAnimations();
}

void SVGSVGElement::resumeFromDocumentSuspension()
{
    unpauseAnimations();
}

// getElementById on SVGSVGElement is restricted to only the child subtree defined by the <svg> element.
// See http://www.w3.org/TR/SVG11/struct.html#InterfaceSVGSVGElement
RefPtr<Element> SVGSVGElement::getElementById(const AtomString& id)
{
    if (id.isNull())
        return nullptr;

    if (!isInTreeScope()) [[unlikely]] {
        for (auto& element : descendantsOfType<Element>(*this)) {
            if (element.getIdAttribute() == id)
                return &element;
        }
        return nullptr;
    }

    RefPtr element = protect(treeScope())->getElementById(id);
    if (element && element->isDescendantOf(*this))
        return element;
    if (protect(treeScope())->containsMultipleElementsWithId(id)) {
        for (auto& element : *treeScope().getAllElementsById(id)) {
            if (element->isDescendantOf(*this))
                return element.ptr();
        }
    }

    return nullptr;
}

bool SVGSVGElement::isValid() const
{
    return SVGTests::isValid();
}

}
