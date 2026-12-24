/*
 * Copyright (C) 2004, 2005, 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006 Rob Buis <buis@kde.org>
 * Copyright (C) 2014 Adobe Systems Incorporated. All rights reserved.
 * Copyright (C) 2018-2022 Apple Inc. All rights reserved.
 * Copyright (C) 2004, 2005 Rob Buis <buis@kde.org>
 * Copyright (C) 2009 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2018-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2005 Oliver Hunt <ojh16@student.canterbury.ac.nz>
 * Copyright (C) 2006 Oliver Hunt <oliver@nerget.com>
 * Copyright (C) 2022 Apple Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2011. All rights reserved.
 * Copyright (C) 2004, 2005, 2007, 2008 Rob Buis <buis@kde.org>
 * Copyright (C) 2010 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2018-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2014-2015 Google Inc. All rights reserved.
 * Copyright (C) 2005 Oliver Hunt <oliver@nerget.com>
 * Copyright (c) 2026 Margen contributors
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

// The render layer's half of the SVG filter primitive elements: building a primitive's filter effect and updating it when an
// attribute changes. These are the elements' own member functions, moved here unchanged from svg/SVGFE*Element.cpp (G3: the
// SVG DOM in crates/svgdom links no filter effect code; filter effects belong to painting). The DOM reaches them through
// DOMSVGRenderLayer (RenderSVGDOMUpdates), and SVGFilterRenderer calls outsets() directly.

#include "config.h"
#include "SVGFilterEffectBuilder.h"

#include "CachedImage.h"
#include "ContainerNodeInlines.h"
#include "DistantLightSource.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "DOMStyleLayer.h"
#include "DOMSVGLayers.h"
#include "ElementChildIteratorInlines.h"
#include "ElementRendererUpdate.h"
#include "FEBlend.h"
#include "FEColorMatrix.h"
#include "FEComponentTransfer.h"
#include "FEComposite.h"
#include "FEConvolveMatrix.h"
#include "FEDiffuseLighting.h"
#include "FEDisplacementMap.h"
#include "FEDropShadow.h"
#include "FEFlood.h"
#include "FEGaussianBlur.h"
#include "FEImage.h"
#include "FEMerge.h"
#include "FEMorphology.h"
#include "FEOffset.h"
#include "FESpecularLighting.h"
#include "FETile.h"
#include "FETurbulence.h"
#include "Filter.h"
#include "FloatRect.h"
#include "Image.h"
#include "ImageBuffer.h"
#include "LocalFrameView.h"
#include "NativeImage.h"
#include "NodeDocument.h"
#include "NodeName.h"
#include "PointLightSource.h"
#include "RenderElement.h"
#include "RendererHandle.h"
#include "SpotLightSource.h"
#include "SVGComponentTransferFunctionElement.h"
#include "SVGComponentTransferFunctionElementInlines.h"
#include "SVGElementInlines.h"
#include "SVGElementTypeHelpers.h"
#include "SVGFEBlendElement.h"
#include "SVGFEColorMatrixElement.h"
#include "SVGFEComponentTransferElement.h"
#include "SVGFECompositeElement.h"
#include "SVGFEConvolveMatrixElement.h"
#include "SVGFEDiffuseLightingElement.h"
#include "SVGFEDisplacementMapElement.h"
#include "SVGFEDistantLightElement.h"
#include "SVGFEDropShadowElement.h"
#include "SVGFEFloodElement.h"
#include "SVGFEGaussianBlurElement.h"
#include "SVGFEImageElement.h"
#include "SVGFELightElement.h"
#include "SVGFEMergeElement.h"
#include "SVGFEMergeNodeElement.h"
#include "SVGFEMorphologyElement.h"
#include "SVGFEOffsetElement.h"
#include "SVGFEPointLightElement.h"
#include "SVGFESpecularLightingElement.h"
#include "SVGFESpotLightElement.h"
#include "SVGFETileElement.h"
#include "SVGFETurbulenceElement.h"
#include "SVGFilterPrimitiveStandardAttributes.h"
#include "SVGFilterRenderer.h"
#include "SVGImage.h"
#include "SVGNames.h"
#include "SVGPreserveAspectRatioValue.h"
#include "SVGRenderingContext.h"
#include "SVGSVGElement.h"


namespace WebCore {

// Calls `function` with the primitive as its own element class. Every filter primitive element is one of these.
template<typename Primitive, typename Function> static decltype(auto) withPrimitiveElement(Primitive& primitive, Function&& function)
{
    if (auto* element = dynamicDowncast<SVGFEBlendElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEColorMatrixElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEComponentTransferElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFECompositeElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEConvolveMatrixElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEDiffuseLightingElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEDisplacementMapElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEDropShadowElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEFloodElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEGaussianBlurElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEImageElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEMergeElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEMorphologyElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFEOffsetElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFESpecularLightingElement>(primitive))
        return function(*element);
    if (auto* element = dynamicDowncast<SVGFETileElement>(primitive))
        return function(*element);
    auto& element = downcast<SVGFETurbulenceElement>(primitive);
    return function(element);
}

// SVGFEImageElement: moved unchanged from the element, which links no image buffer code.
std::tuple<RefPtr<ImageBuffer>, FloatRect> SVGFEImageElement::imageBufferForEffect(const GraphicsContext& destinationContext) const
{
    auto targetElement = dynamicDowncast<SVGElement>(SVGURIReference::targetElementFromIRIString(href(), const_cast<SVGFEImageElement&>(*this).treeScopeForSVGReferences()).element);
    if (!targetElement)
        return { };

    if (isShadowIncludingDescendantOf(targetElement.get()))
        return { };

    std::tuple<RefPtr<ImageBuffer>, FloatRect> result;
    DOMLayerRegistry::render().svg().renderElementToImageBuffer(*targetElement, destinationContext, [&result](RefPtr<ImageBuffer>&& imageBuffer, const FloatRect& imageRect) {
        result = { WTF::move(imageBuffer), imageRect };
    });
    return result;
}

// SVGFilterPrimitiveStandardAttributes: moved unchanged from the element, which keeps its effect as a RenderingResource handle.
RefPtr<FilterEffect> SVGFilterPrimitiveStandardAttributes::filterEffect(const FilterEffectVector& inputs, const GraphicsContext& destinationContext)
{
    if (!m_effect)
        m_effect = DOMLayerRegistry::render().svg().createFilterEffect(*this, inputs, destinationContext);
    RefPtr effect = SVGFilterEffectBuilder::filterEffect(m_effect.get());
    if (effect)
        updateTaintsOrigin(*effect, inputs);
    return effect;
}

void SVGFilterPrimitiveStandardAttributes::updateTaintsOrigin(FilterEffect& effect, const FilterEffectVector& inputs) const
{
    // §16.3: output is tainted if this primitive or any input is tainted.
    bool taint = taintsOrigin() || std::ranges::any_of(inputs, [](auto& input) {
        return input->taintsOrigin();
    });
    effect.setTaintsOrigin(taint);
    // §16.4: feDisplacementMap pass-through when in2 is tainted.
    if (auto* displacementMap = dynamicDowncast<FEDisplacementMap>(effect))
        displacementMap->setIn2IsTainted(inputs.size() > 1 && inputs[1]->taintsOrigin());
}

RefPtr<FilterEffect> SVGFilterEffectBuilder::createFilterEffect(SVGFilterPrimitiveStandardAttributes& primitive, const FilterEffectVector& inputs, const GraphicsContext& destination)
{
    return withPrimitiveElement(primitive, [&](auto& element) -> RefPtr<FilterEffect> {
        return element.createFilterEffect(inputs, destination);
    });
}

// The elements without these member functions keep their effect as it is (the effect is rebuilt instead when the change needs it).
bool SVGFilterEffectBuilder::setFilterEffectAttribute(SVGFilterPrimitiveStandardAttributes& primitive, FilterEffect& effect, const QualifiedName& attribute)
{
    return withPrimitiveElement(primitive, [&](auto& element) -> bool {
        if constexpr (requires { element.setFilterEffectAttribute(effect, attribute); })
            return element.setFilterEffectAttribute(effect, attribute);
        else
            return false;
    });
}

bool SVGFilterEffectBuilder::setFilterEffectAttributeFromChild(SVGFilterPrimitiveStandardAttributes& primitive, FilterEffect& effect, const Element& child, const QualifiedName& attribute)
{
    return withPrimitiveElement(primitive, [&](auto& element) -> bool {
        if constexpr (requires { element.setFilterEffectAttributeFromChild(effect, child, attribute); })
            return element.setFilterEffectAttributeFromChild(effect, child, attribute);
        else
            return false;
    });
}

// Only the primitives that move or blur their input have outsets.
IntOutsets SVGFilterEffectBuilder::outsets(const SVGFilterPrimitiveStandardAttributes& primitive, const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits)
{
    return withPrimitiveElement(primitive, [&](auto& element) -> IntOutsets {
        if constexpr (requires { element.outsets(targetBoundingBox, primitiveUnits); })
            return element.outsets(targetBoundingBox, primitiveUnits);
        else
            return { };
    });
}

// SVGFELightElement: the light source of the light element's kind (it was a virtual function of the three kinds).
Ref<LightSource> SVGFELightElement::lightSource() const
{
    if (is<SVGFEPointLightElement>(*this))
        return PointLightSource::create({ x(), y(), z() });
    if (is<SVGFESpotLightElement>(*this))
        return SpotLightSource::create({ x(), y(), z() }, { pointsAtX(), pointsAtY(), pointsAtZ() }, specularExponent(), limitingConeAngle());
    ASSERT(is<SVGFEDistantLightElement>(*this));
    return DistantLightSource::create(azimuth(), elevation());
}

// SVGFEBlendElement

bool SVGFEBlendElement::setFilterEffectAttribute(FilterEffect& effect, const QualifiedName& attrName)
{
    auto& feBlend = downcast<FEBlend>(effect);
    if (attrName == SVGNames::modeAttr)
        return feBlend.setBlendMode(mode());

    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFEBlendElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    return FEBlend::create(mode());
}

// SVGFEColorMatrixElement

bool SVGFEColorMatrixElement::setFilterEffectAttribute(FilterEffect& effect, const QualifiedName& attrName)
{
    auto& feColorMatrix = downcast<FEColorMatrix>(effect);

    if (attrName == SVGNames::typeAttr)
        return feColorMatrix.setType(type());
    if (attrName == SVGNames::valuesAttr)
        return feColorMatrix.setValues(values());

    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFEColorMatrixElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    Vector<float> filterValues;
    ColorMatrixType filterType = type();

    // Use defaults if values is empty (SVG 1.1 15.10).
    if (!hasAttribute(SVGNames::valuesAttr)) {
        switch (filterType) {
        case ColorMatrixType::FECOLORMATRIX_TYPE_MATRIX: {
            static constexpr unsigned matrixValueCount = 20;
            filterValues = Vector<float>(matrixValueCount, [](size_t i) {
                return (i % 6) ? 0.0 : 1.0;
            });
            break;
        }
        case ColorMatrixType::FECOLORMATRIX_TYPE_HUEROTATE:
            filterValues = { 0 };
            break;
        case ColorMatrixType::FECOLORMATRIX_TYPE_SATURATE:
            filterValues = { 1 };
            break;
        default:
            break;
        }
    } else {
        filterValues = values();
        filterValues.shrinkToFit();

        if (!FEColorMatrix::areValuesValidForType(type(), filterValues))
            return nullptr;
    }

    return FEColorMatrix::create(filterType, WTF::move(filterValues));
}

// SVGFEComponentTransferElement

RefPtr<FilterEffect> SVGFEComponentTransferElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    ComponentTransferFunctions functions;

    for (Ref child : childrenOfType<SVGComponentTransferFunctionElement>(*this))
        functions[child->channel()] = child->transferFunction();

    return FEComponentTransfer::create(WTF::move(functions));
}

bool SVGFEComponentTransferElement::setFilterEffectAttributeFromChild(FilterEffect& filterEffect, const Element& childElement, const QualifiedName& attrName)
{
    ASSERT(isRelevantTransferFunctionElement(childElement));

    RefPtr child = dynamicDowncast<SVGComponentTransferFunctionElement>(childElement);
    ASSERT(child);
    if (!child)
        return false;

    auto& effect = downcast<FEComponentTransfer>(filterEffect);

    switch (attrName.nodeName()) {
    case AttributeNames::typeAttr:
        return effect.setType(child->channel(), child->type());
    case AttributeNames::slopeAttr:
        return effect.setSlope(child->channel(), child->slope());
    case AttributeNames::interceptAttr:
        return effect.setIntercept(child->channel(), child->intercept());
    case AttributeNames::amplitudeAttr:
        return effect.setAmplitude(child->channel(), child->amplitude());
    case AttributeNames::exponentAttr:
        return effect.setExponent(child->channel(), child->exponent());
    case AttributeNames::offsetAttr:
        return effect.setOffset(child->channel(), child->offset());
    case AttributeNames::tableValuesAttr:
        return effect.setTableValues(protect(child)->channel(), child->tableValues());
    default:
        break;
    }
    return false;
}

// SVGFECompositeElement

bool SVGFECompositeElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    auto& effect = downcast<FEComposite>(filterEffect);
    switch (attrName.nodeName()) {
    case AttributeNames::operatorAttr:
        return effect.setOperation(svgOperator());
    case AttributeNames::k1Attr:
        return effect.setK1(k1());
    case AttributeNames::k2Attr:
        return effect.setK2(k2());
    case AttributeNames::k3Attr:
        return effect.setK3(k3());
    case AttributeNames::k4Attr:
        return effect.setK4(k4());
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFECompositeElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    return FEComposite::create(svgOperator(), k1(), k2(), k3(), k4());
}

// SVGFEConvolveMatrixElement

bool SVGFEConvolveMatrixElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    auto& effect = downcast<FEConvolveMatrix>(filterEffect);
    switch (attrName.nodeName()) {
    case AttributeNames::edgeModeAttr:
        return effect.setEdgeMode(edgeMode());
    case AttributeNames::divisorAttr:
        return effect.setDivisor(divisor());
    case AttributeNames::biasAttr:
        return effect.setBias(bias());
    case AttributeNames::targetXAttr:
    case AttributeNames::targetYAttr:
        return effect.setTargetOffset(IntPoint(targetX(), targetY()));
    case AttributeNames::kernelUnitLengthAttr:
        return effect.setKernelUnitLength(FloatPoint(kernelUnitLengthX(), kernelUnitLengthY()));
    case AttributeNames::preserveAlphaAttr:
        return effect.setPreserveAlpha(preserveAlpha());
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFEConvolveMatrixElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    auto filterOrder = [&] () {
        if (m_hasInvalidOrderAttribute)
            return IntSize();
        return IntSize(orderX(), orderY());
    };

    auto filterDivisor = [&] (const SVGNumberList& kernelMatrix) {
        // The spec says a divisor of zero is the same as none.
        if (hasAttribute(SVGNames::divisorAttr) && divisor())
            return divisor();

        float filterDivisor = 0;

        // The spec says the default value is the sum of all values in kernelMatrix.
        for (auto& item : kernelMatrix.items())
            filterDivisor += item->value();

        // The spec says if the sum is zero, then the divisor is set to the initial value.
        return filterDivisor ? filterDivisor : initialDivisorValue;
    };

    auto filterTarget = [&] (const IntSize& order) {
        // The spec says the default value is: targetX = floor ( orderX / 2 ))
        return IntPoint(
            hasAttribute(SVGNames::targetXAttr) ? targetX() : order.width() / 2,
            hasAttribute(SVGNames::targetYAttr) ? targetY() : order.height() / 2
        );
    };

    auto filterKernelUnitLength = [&] () {
        // Spec says default kernelUnitLength is 1.0.
        if (!hasAttribute(SVGNames::kernelUnitLengthAttr))
            return FloatSize(1, 1);
        return FloatSize(kernelUnitLengthX(), kernelUnitLengthY());
    };

    // Spec says order must be > 0. Bail if it is not.
    auto order = filterOrder();
    if (order.isEmpty())
        return nullptr;

    Ref kernelMatrix = this->kernelMatrix();

    // The spec says this is a requirement, and should bail out if fails
    if (order.unclampedArea() != kernelMatrix->length())
        return nullptr;

    auto divisor = filterDivisor(kernelMatrix.get());

    auto target = filterTarget(order);
    if (!IntRect({ }, order).contains(target))
        return nullptr;

    // Spec says the specified kernelUnitLength cannot be negative or zero.
    auto kernelUnitLength = filterKernelUnitLength();
    if (kernelUnitLength.isEmpty())
        return nullptr;

    return FEConvolveMatrix::create(order, divisor, bias(), target, edgeMode(), FloatPoint(kernelUnitLength), preserveAlpha(), kernelMatrix.get());
}

// A lighting primitive without a light source is transparent black. The rest of the filter still applies.
static Ref<FilterEffect> transparentBlack()
{
    return FEFlood::create(Color::transparentBlack, 0);
}

// SVGFEDiffuseLightingElement

bool SVGFEDiffuseLightingElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    // Without a light source the effect is a transparent flood, which has nothing to set.
    if (!is<FEDiffuseLighting>(filterEffect))
        return false;

    auto& effect = downcast<FEDiffuseLighting>(filterEffect);
    auto lightElement = [this] {
        return SVGFELightElement::findLightElement(this);
    };

    switch (attrName.nodeName()) {
    case AttributeNames::lighting_colorAttr:
        return effect.setLightingColor(DOMLayerRegistry::style().svg().lightingColorResolvingCurrentColorApplyingColorFilter(rendererHandle()->computedStyle()));
    case AttributeNames::surfaceScaleAttr:
        return effect.setSurfaceScale(surfaceScale());
    case AttributeNames::diffuseConstantAttr:
        return effect.setDiffuseConstant(diffuseConstant());
    case AttributeNames::azimuthAttr:
        return effect.lightSource().setAzimuth(lightElement()->azimuth());
    case AttributeNames::elevationAttr:
        return effect.lightSource().setElevation(lightElement()->elevation());
    case AttributeNames::xAttr:
        return effect.lightSource().setX(lightElement()->x());
    case AttributeNames::yAttr:
        return effect.lightSource().setY(lightElement()->y());
    case AttributeNames::zAttr:
        return effect.lightSource().setZ(lightElement()->z());
    case AttributeNames::pointsAtXAttr:
        return effect.lightSource().setPointsAtX(lightElement()->pointsAtX());
    case AttributeNames::pointsAtYAttr:
        return effect.lightSource().setPointsAtY(lightElement()->pointsAtY());
    case AttributeNames::pointsAtZAttr:
        return effect.lightSource().setPointsAtZ(lightElement()->pointsAtZ());
    case AttributeNames::specularExponentAttr:
        return effect.lightSource().setSpecularExponent(lightElement()->specularExponent());
    case AttributeNames::limitingConeAngleAttr:
        return effect.lightSource().setLimitingConeAngle(lightElement()->limitingConeAngle());
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFEDiffuseLightingElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    RefPtr lightElement = SVGFELightElement::findLightElement(this);
    if (!lightElement)
        return transparentBlack();

    CheckedPtr renderer = rendererHandle();
    if (!renderer)
        return nullptr;

    Ref lightSource = lightElement->lightSource();
    return FEDiffuseLighting::create(DOMLayerRegistry::style().svg().lightingColorResolvingCurrentColorApplyingColorFilter(renderer->computedStyle()), surfaceScale(), diffuseConstant(), kernelUnitLengthX(), kernelUnitLengthY(), WTF::move(lightSource));
}

// SVGFEDisplacementMapElement

bool SVGFEDisplacementMapElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    auto& effect = downcast<FEDisplacementMap>(filterEffect);
    switch (attrName.nodeName()) {
    case AttributeNames::xChannelSelectorAttr:
        return effect.setXChannelSelector(xChannelSelector());
    case AttributeNames::yChannelSelectorAttr:
        return effect.setYChannelSelector(yChannelSelector());
    case AttributeNames::scaleAttr:
        return effect.setScale(scale());
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

IntOutsets SVGFEDisplacementMapElement::outsets(const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits) const
{
    auto halfScale = std::abs(scale() / 2);
    auto maxDisplacement = FloatSize { halfScale, halfScale };
    auto adjustedDisplacement = SVGFilterRenderer::calculateResolvedSize(maxDisplacement, targetBoundingBox, primitiveUnits);
    return FEDisplacementMap::calculateOutsets(adjustedDisplacement);
}

RefPtr<FilterEffect> SVGFEDisplacementMapElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    return FEDisplacementMap::create(xChannelSelector(), yChannelSelector(), scale());
}

// SVGFEDropShadowElement

// The spec says a negative standard deviation is the same as zero, each axis on its own.
template<typename Primitive> static FloatSize usedStdDeviation(const Primitive& primitive)
{
    return { std::max(primitive.stdDeviationX(), 0.0f), std::max(primitive.stdDeviationY(), 0.0f) };
}

bool SVGFEDropShadowElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    auto& effect = downcast<FEDropShadow>(filterEffect);
    switch (attrName.nodeName()) {
    case AttributeNames::stdDeviationAttr: {
        auto stdDeviation = usedStdDeviation(*this);
        bool stdDeviationXChanged = effect.setStdDeviationX(stdDeviation.width());
        bool stdDeviationYChanged = effect.setStdDeviationY(stdDeviation.height());
        return stdDeviationXChanged || stdDeviationYChanged;
    }
    case AttributeNames::dxAttr:
        return effect.setDx(dx());
    case AttributeNames::dyAttr:
        return effect.setDy(dy());
    case AttributeNames::flood_colorAttr:
        return effect.setShadowColor(DOMLayerRegistry::style().svg().floodColorResolvingCurrentColor(rendererHandle()->computedStyle()));
    case AttributeNames::flood_opacityAttr:
        return effect.setShadowOpacity(DOMLayerRegistry::style().svg().floodOpacity(rendererHandle()->computedStyle()));
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

IntOutsets SVGFEDropShadowElement::outsets(const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits) const
{
    auto offset = SVGFilterRenderer::calculateResolvedSize({ dx(), dy() }, targetBoundingBox, primitiveUnits);
    auto stdDeviation = SVGFilterRenderer::calculateResolvedSize(usedStdDeviation(*this), targetBoundingBox, primitiveUnits);
    return FEDropShadow::calculateOutsets(offset, stdDeviation);
}

RefPtr<FilterEffect> SVGFEDropShadowElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    CheckedPtr renderer = rendererHandle();
    if (!renderer)
        return nullptr;

    auto stdDeviation = usedStdDeviation(*this);
    auto& style = renderer->computedStyle();
    return FEDropShadow::create(stdDeviation.width(), stdDeviation.height(), dx(), dy(), DOMLayerRegistry::style().svg().floodColorResolvingCurrentColorApplyingColorFilter(style), DOMLayerRegistry::style().svg().floodOpacity(style));
}

// SVGFEFloodElement

bool SVGFEFloodElement::setFilterEffectAttribute(FilterEffect& effect, const QualifiedName& attrName)
{
    CheckedPtr renderer = rendererHandle();
    ASSERT(renderer);
    auto& style = renderer->computedStyle();

    auto& feFlood = downcast<FEFlood>(effect);
    if (attrName == SVGNames::flood_colorAttr)
        return feFlood.setFloodColor(DOMLayerRegistry::style().svg().floodColorResolvingCurrentColor(style));
    if (attrName == SVGNames::flood_opacityAttr)
        return feFlood.setFloodOpacity(DOMLayerRegistry::style().svg().floodOpacity(style));

    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFEFloodElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    CheckedPtr renderer = rendererHandle();
    if (!renderer)
        return nullptr;

    auto& style = renderer->computedStyle();
    return FEFlood::create(DOMLayerRegistry::style().svg().floodColorResolvingCurrentColorApplyingColorFilter(style), DOMLayerRegistry::style().svg().floodOpacity(style));
}

// SVGFEGaussianBlurElement

bool SVGFEGaussianBlurElement::setFilterEffectAttribute(FilterEffect& effect, const QualifiedName& attrName)
{
    auto& feGaussianBlur = downcast<FEGaussianBlur>(effect);

    if (attrName == SVGNames::stdDeviationAttr) {
        auto stdDeviation = usedStdDeviation(*this);
        bool stdDeviationXChanged = feGaussianBlur.setStdDeviationX(stdDeviation.width());
        bool stdDeviationYChanged = feGaussianBlur.setStdDeviationY(stdDeviation.height());
        return stdDeviationXChanged || stdDeviationYChanged;
    }

    if (attrName == SVGNames::edgeModeAttr)
        return feGaussianBlur.setEdgeMode(edgeMode());

    ASSERT_NOT_REACHED();
    return false;
}

IntOutsets SVGFEGaussianBlurElement::outsets(const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits) const
{
    auto stdDeviation = SVGFilterRenderer::calculateResolvedSize(usedStdDeviation(*this), targetBoundingBox, primitiveUnits);
    return FEGaussianBlur::calculateOutsets(stdDeviation);
}

RefPtr<FilterEffect> SVGFEGaussianBlurElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    auto stdDeviation = usedStdDeviation(*this);
    return FEGaussianBlur::create(stdDeviation.width(), stdDeviation.height(), edgeMode());
}

// SVGFEImageElement

RefPtr<FilterEffect> SVGFEImageElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext& destinationContext) const
{
    if (RefPtr cachedImage = m_cachedImage) {
        RefPtr image = cachedImage->imageForRenderer(renderer());
        if (!image || image->isNull())
            return nullptr;

        RefPtr nativeImage = image->currentPreTransformedNativeImage();
        if (!nativeImage)
            return nullptr;

        auto imageRect = FloatRect { { }, image->size() };
        return FEImage::create({ nativeImage.releaseNonNull() }, imageRect, preserveAspectRatio());
    }

    auto [imageBuffer, imageRect] = imageBufferForEffect(destinationContext);
    if (!imageBuffer)
        return nullptr;

    return FEImage::create({ imageBuffer.releaseNonNull() }, imageRect, preserveAspectRatio());
}

// An SVG image has no pixels of its own. Drawn at its natural size and then enlarged it would be blurred, and the view that
// the fragment of the URL names would be lost.
RefPtr<FilterEffect> SVGFilterEffectBuilder::createVectorImageEffect(const SVGFilterPrimitiveStandardAttributes& primitive, const Filter& filter, const std::optional<FilterEffectGeometry>& geometry, const GraphicsContext& destinationContext)
{
    auto* element = dynamicDowncast<SVGFEImageElement>(primitive);
    if (!element || !element->m_cachedImage)
        return nullptr;

    RefPtr image = protect(element->m_cachedImage)->imageForRenderer(element->renderer());
    if (!image || image->isNull() || !image->isSVGImage())
        return nullptr;

    // The primitive subregion, as FilterEffect::calculatePrimitiveSubregion() has it for an effect without inputs.
    auto subregionSize = filter.filterRegion().size();
    if (geometry) {
        subregionSize.setWidth(geometry->width().value_or(subregionSize.width()));
        subregionSize.setHeight(geometry->height().value_or(subregionSize.height()));
    }
    if (subregionSize.isEmpty())
        return nullptr;

    // What the image shows of itself: the view its address asks for, or else its view box.
    auto url = element->document().encodingParseURL(element->href());
    FloatSize viewSize;
    if (RefPtr frameView = downcast<SVGImage>(*image).frameView())
        frameView->scrollToFragment(url);
    if (RefPtr rootElement = downcast<SVGImage>(*image).rootElement())
        viewSize = rootElement->currentViewBoxRect().size();

    // Without a size of its own the image takes that of the view, and without a view that of the subregion.
    float width = 0;
    float height = 0;
    FloatSize ratio;
    image->computeIntrinsicDimensions(width, height, ratio);
    auto imageSize = width > 0 && height > 0 ? FloatSize { width, height } : viewSize;
    if (imageSize.isEmpty())
        imageSize = subregionSize;

    auto preserveAspectRatio = element->preserveAspectRatio();
    auto shownSize = subregionSize;
    if (preserveAspectRatio.align() != SVGPreserveAspectRatioValue::SVG_PRESERVEASPECTRATIO_NONE) {
        auto horizontal = subregionSize.width() / imageSize.width();
        auto vertical = subregionSize.height() / imageSize.height();
        bool fillsSubregion = preserveAspectRatio.meetOrSlice() == SVGPreserveAspectRatioValue::SVG_MEETORSLICE_SLICE;
        shownSize = imageSize * (fillsSubregion ? std::max(horizontal, vertical) : std::min(horizontal, vertical));
    }

    auto scale = filter.filterScale();
    ImageBuffer::sizeNeedsClamping(shownSize, scale);
    auto pixelSize = expandedIntSize(shownSize * scale);

    // The image is laid out in the shape of its view and stretched to the size shown, so the preserveAspectRatio of its root
    // element has nothing to decide (SVG 2, 12.3). A container has whole pixels, so a small view is laid out larger. Without
    // a view the content does not scale with its container.
    auto containerSize = imageSize;
    if (!viewSize.isEmpty())
        containerSize = viewSize * std::ceil(std::max({ 1.f, pixelSize.width() / viewSize.width(), pixelSize.height() / viewSize.height() }));
    RefPtr sizedImage = image->createForContainer(containerSize, 1, url);
    RefPtr buffer = ImageBuffer::create(pixelSize, destinationContext.renderingMode(), RenderingPurpose::Unspecified, 1, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!sizedImage || !buffer)
        return nullptr;
    buffer->context().drawImage(*sizedImage, FloatRect { { }, FloatSize { pixelSize } });

    RefPtr nativeImage = ImageBuffer::sinkIntoNativeImage(WTF::move(buffer));
    if (!nativeImage)
        return nullptr;
    return FEImage::create({ nativeImage.releaseNonNull() }, FloatRect { { }, FloatSize { pixelSize } }, preserveAspectRatio);
}

// SVGFEMergeElement

RefPtr<FilterEffect> SVGFEMergeElement::createFilterEffect(const FilterEffectVector& inputs, const GraphicsContext&) const
{
    return FEMerge::create(inputs.size());
}

// SVGFEMorphologyElement

bool SVGFEMorphologyElement::setFilterEffectAttribute(FilterEffect& effect, const QualifiedName& attrName)
{
    auto& feMorphology = downcast<FEMorphology>(effect);
    if (attrName == SVGNames::operatorAttr)
        return feMorphology.setMorphologyOperator(svgOperator());
    if (attrName == SVGNames::radiusAttr) {
        // Both setRadius functions should be evaluated separately.
        bool isRadiusXChanged = feMorphology.setRadiusX(radiusX());
        bool isRadiusYChanged = feMorphology.setRadiusY(radiusY());
        return isRadiusXChanged || isRadiusYChanged;
    }

    ASSERT_NOT_REACHED();
    return false;
}

IntOutsets SVGFEMorphologyElement::outsets(const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits) const
{
    auto radius = SVGFilterRenderer::calculateResolvedSize({ radiusX(), radiusY() }, targetBoundingBox, primitiveUnits);
    return { static_cast<int>(radius.height()), static_cast<int>(radius.width()), static_cast<int>(radius.height()), static_cast<int>(radius.width()) };
}

RefPtr<FilterEffect> SVGFEMorphologyElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    // "A negative or zero value disables the effect of the given filter
    // primitive (i.e., the result is the filter input image)."
    // https://drafts.fxtf.org/filters/#element-attrdef-femorphology-radius
    // This is handled by FEMorphology.
    return FEMorphology::create(svgOperator(), radiusX(), radiusY());
}

// SVGFEOffsetElement

bool SVGFEOffsetElement::setFilterEffectAttribute(FilterEffect& effect, const QualifiedName& attrName)
{
    auto& offset = downcast<FEOffset>(effect);

    if (attrName == SVGNames::dxAttr)
        return offset.setDx(dx());
    if (attrName == SVGNames::dyAttr)
        return offset.setDy(dy());

    ASSERT_NOT_REACHED();
    return false;
}

IntOutsets SVGFEOffsetElement::outsets(const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits) const
{
    auto offset = SVGFilterRenderer::calculateResolvedSize({ dx(), dy() }, targetBoundingBox, primitiveUnits);
    return FEOffset::calculateOutsets(offset);
}

RefPtr<FilterEffect> SVGFEOffsetElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    return FEOffset::create(dx(), dy());
}

// SVGFESpecularLightingElement

bool SVGFESpecularLightingElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    // Without a light source the effect is a transparent flood, which has nothing to set.
    if (!is<FESpecularLighting>(filterEffect))
        return false;

    auto& effect = downcast<FESpecularLighting>(filterEffect);
    auto lightElement = [this] {
        return SVGFELightElement::findLightElement(this);
    };

    switch (attrName.nodeName()) {
    case AttributeNames::lighting_colorAttr:
        return effect.setLightingColor(DOMLayerRegistry::style().svg().lightingColorResolvingCurrentColorApplyingColorFilter(rendererHandle()->computedStyle()));
    case AttributeNames::surfaceScaleAttr:
        return effect.setSurfaceScale(surfaceScale());
    case AttributeNames::specularConstantAttr:
        return effect.setSpecularConstant(specularConstant());
    case AttributeNames::specularExponentAttr:
        return effect.setSpecularExponent(specularExponent());
    case AttributeNames::azimuthAttr:
        return effect.lightSource().setAzimuth(lightElement()->azimuth());
    case AttributeNames::elevationAttr:
        return effect.lightSource().setElevation(lightElement()->elevation());
    case AttributeNames::xAttr:
        return effect.lightSource().setX(lightElement()->x());
    case AttributeNames::yAttr:
        return effect.lightSource().setY(lightElement()->y());
    case AttributeNames::zAttr:
        return effect.lightSource().setZ(lightElement()->z());
    case AttributeNames::pointsAtXAttr:
        return effect.lightSource().setPointsAtX(lightElement()->pointsAtX());
    case AttributeNames::pointsAtYAttr:
        return effect.lightSource().setPointsAtY(lightElement()->pointsAtY());
    case AttributeNames::pointsAtZAttr:
        return effect.lightSource().setPointsAtZ(lightElement()->pointsAtZ());
    case AttributeNames::limitingConeAngleAttr:
        return effect.lightSource().setLimitingConeAngle(lightElement()->limitingConeAngle());
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFESpecularLightingElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    RefPtr lightElement = SVGFELightElement::findLightElement(this);
    if (!lightElement)
        return transparentBlack();

    CheckedPtr renderer = rendererHandle();
    if (!renderer)
        return nullptr;

    Ref lightSource = lightElement->lightSource();
    return FESpecularLighting::create(DOMLayerRegistry::style().svg().lightingColorResolvingCurrentColorApplyingColorFilter(renderer->computedStyle()), surfaceScale(), specularConstant(), specularExponent(), kernelUnitLengthX(), kernelUnitLengthY(), WTF::move(lightSource));
}

// SVGFETileElement

RefPtr<FilterEffect> SVGFETileElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    return FETile::create();
}

// SVGFETurbulenceElement

// The spec says a negative value is an error, for which the attribute has its initial value: zero on both axes.
static FloatSize usedBaseFrequency(const SVGFETurbulenceElement& primitive)
{
    FloatSize frequency { primitive.baseFrequencyX(), primitive.baseFrequencyY() };
    return frequency.width() < 0 || frequency.height() < 0 ? FloatSize { } : frequency;
}

bool SVGFETurbulenceElement::setFilterEffectAttribute(FilterEffect& filterEffect, const QualifiedName& attrName)
{
    auto& effect = downcast<FETurbulence>(filterEffect);
    switch (attrName.nodeName()) {
    case AttributeNames::typeAttr:
        return effect.setType(type());
    case AttributeNames::stitchTilesAttr:
        return effect.setStitchTiles(stitchTiles());
    case AttributeNames::baseFrequencyAttr: {
        auto baseFrequency = usedBaseFrequency(*this);
        bool baseFrequencyXChanged = effect.setBaseFrequencyX(baseFrequency.width());
        bool baseFrequencyYChanged = effect.setBaseFrequencyY(baseFrequency.height());
        return baseFrequencyXChanged || baseFrequencyYChanged;
    }
    case AttributeNames::seedAttr:
        return effect.setSeed(seed());
    case AttributeNames::numOctavesAttr:
        return effect.setNumOctaves(numOctaves());
    default:
        break;
    }
    ASSERT_NOT_REACHED();
    return false;
}

RefPtr<FilterEffect> SVGFETurbulenceElement::createFilterEffect(const FilterEffectVector&, const GraphicsContext&) const
{
    auto baseFrequency = usedBaseFrequency(*this);
    return FETurbulence::create(type(), baseFrequency.width(), baseFrequency.height(), numOctaves(), seed(), stitchTiles() == SVG_STITCHTYPE_STITCH);
}

} // namespace WebCore
