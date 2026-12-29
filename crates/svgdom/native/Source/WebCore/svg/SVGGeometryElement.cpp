/*
 * Copyright (C) 2004, 2005, 2006, 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006, 2007 Rob Buis <buis@kde.org>
 * Copyright (C) 2018-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2018 Adobe Systems Incorporated. All rights reserved.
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
#include "SVGGeometryElement.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "DOMSVGLayers.h"
#include "FloatPoint.h"

#include "ContainerNodeInlines.h"
#include "DOMPoint.h"
#include "NodeDocument.h"
#include "Path.h"
#include "SVGAttributeValues.h"
#include "SVGDocumentExtensions.h"
#include "SVGPathUtilities.h"
#include "SVGPoint.h"
#include "SVGPropertyOwnerRegistry.h"
#include "SVGShapePath.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(SVGGeometryElement);

SVGGeometryElement::SVGGeometryElement(const QualifiedName& tagName, Document& document, UniqueRef<SVGPropertyRegistry>&& propertyRegistry)
    : SVGGraphicsElement(tagName, document, WTF::move(propertyRegistry))
{
    static bool didRegistration = false;
    if (!didRegistration) [[unlikely]] {
        didRegistration = true;
        PropertyRegistry::registerProperty<SVGNames::pathLengthAttr, &SVGGeometryElement::m_pathLength>();
    }
}

float SVGGeometryElement::calculateTotalLength() const
{
    if (auto length = DOMLayerRegistry::render().svg().shapeTotalLength(*this))
        return *length;
    return shapeElementPathWithoutRenderer(*this).length();
}

float SVGGeometryElement::getTotalLength() const
{
    protect(document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, this);
    return calculateTotalLength();
}

ExceptionOr<Ref<SVGPoint>> SVGGeometryElement::calculatePointAtLength(float distance) const
{
    // Spec: If the length of the path cannot be computed, throw an InvalidStateError. An element that is not rendered has a
    // path too, so only one without a path is left.
    auto path = renderer() ? shapeElementPath(*this) : shapeElementPathWithoutRenderer(*this);
    if (path.isEmpty())
        return Exception { ExceptionCode::InvalidStateError, "The element has no path."_s };

    auto point = DOMLayerRegistry::render().svg().shapePointAtLength(*this, distance);
    if (!point)
        point = path.pointAtLength(distance);

    // Spec: Return a newly created, detached SVGPoint object.
    return SVGPoint::create(*point);
}

ExceptionOr<Ref<SVGPoint>> SVGGeometryElement::getPointAtLength(float distance) const
{
    protect(document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, this);

    // Spec: Clamp distance to [0, length].
    distance = clampTo<float>(distance, 0, calculateTotalLength());

    return calculatePointAtLength(distance);
}

bool SVGGeometryElement::isPointInFill(DOMPointInit&& pointInit)
{
    protect(document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, this);

    FloatPoint point {static_cast<float>(pointInit.x), static_cast<float>(pointInit.y)};
    return DOMLayerRegistry::render().svg().shapeIsPointInFill(*this, point).value_or(false);
}

bool SVGGeometryElement::isPointInStroke(DOMPointInit&& pointInit)
{
    protect(document())->updateLayoutIgnorePendingStylesheets({ LayoutOptions::TreatContentVisibilityHiddenAsVisible, LayoutOptions::TreatContentVisibilityAutoAsVisible }, this);

    FloatPoint point {static_cast<float>(pointInit.x), static_cast<float>(pointInit.y)};
    return DOMLayerRegistry::render().svg().shapeIsPointInStroke(*this, point).value_or(false);
}

void SVGGeometryElement::attributeChanged(const QualifiedName& name, const AtomString& oldValue, const AtomString& newValue, AttributeModificationReason attributeModificationReason)
{
    if (name == SVGNames::pathLengthAttr) {
        Ref pathLength = m_pathLength;
        pathLength->setBaseValInternal(numberOrInitialValue(newValue, 0));
        if (pathLength->baseVal() < 0)
            protect(protect(document())->svgExtensions())->reportError("A negative value for path attribute <pathLength> is not allowed"_s);
    }

    SVGGraphicsElement::attributeChanged(name, oldValue, newValue, attributeModificationReason);
}

void SVGGeometryElement::svgAttributeChanged(const QualifiedName& attrName)
{
    if (PropertyRegistry::isKnownAttribute(attrName)) {
        ASSERT(attrName == SVGNames::pathLengthAttr);
        InstanceInvalidationGuard guard(*this);
        updateSVGRendererForElementChange();
        return;
    }

    SVGGraphicsElement::svgAttributeChanged(attrName);
}

}
