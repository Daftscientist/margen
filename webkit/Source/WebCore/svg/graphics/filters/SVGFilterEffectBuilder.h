// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "FilterEffect.h"
#include "FilterEffectGeometry.h"
#include "SVGFilterPrimitiveStandardAttributes.h"

namespace WebCore {

// Builds and updates the filter effect of an SVG filter primitive element (feBlend, feFlood, ...). This is painting, so it
// lives in the render layer: the SVG DOM (crates/svgdom) keeps the elements and their attributes and asks for the effect
// through DOMSVGRenderLayer, and links no filter effect code. Each operation calls the element's own member function, which
// SVGFilterEffectBuilder.cpp defines. An element without that member function gets the answer the element base class gave
// before (no outsets; an attribute change leaves the effect as it is).
class SVGFilterEffectBuilder {
public:
    // The effect behind the handle an element keeps (SVGFilterPrimitiveStandardAttributes::m_effect): the handle is only ever
    // one of the effects createFilterEffect built.
    static FilterEffect* filterEffect(RenderingResource* handle)
    {
        return handle ? &downcast<FilterEffect>(static_cast<FilterFunction&>(*handle)) : nullptr;
    }

    static RefPtr<FilterEffect> createFilterEffect(SVGFilterPrimitiveStandardAttributes&, const FilterEffectVector& inputs, const GraphicsContext& destination);
    // For an feImage that shows an SVG image: an effect with the image drawn at the size at which this filter shows it.
    // Nothing for every other primitive.
    static RefPtr<FilterEffect> createVectorImageEffect(const SVGFilterPrimitiveStandardAttributes&, const Filter&, const std::optional<FilterEffectGeometry>&, const GraphicsContext& destination);
    // Whether the effect changed (and needs repainting).
    static bool setFilterEffectAttribute(SVGFilterPrimitiveStandardAttributes&, FilterEffect&, const QualifiedName&);
    static bool setFilterEffectAttributeFromChild(SVGFilterPrimitiveStandardAttributes&, FilterEffect&, const Element& child, const QualifiedName&);
    // How far the primitive's result can reach outside its input (offsets, blur radii), for the filter region.
    static IntOutsets outsets(const SVGFilterPrimitiveStandardAttributes&, const FloatRect& targetBoundingBox, SVGUnitTypes::SVGUnitType primitiveUnits);
};

} // namespace WebCore
