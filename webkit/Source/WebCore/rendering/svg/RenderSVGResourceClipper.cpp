/*
 * Copyright (C) 2004, 2005, 2007, 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006, 2007, 2008 Rob Buis <buis@kde.org>
 * Copyright (C) Research In Motion Limited 2009-2010. All rights reserved.
 * Copyright (C) 2011 Dirk Schulze <krit@webkit.org>
 * Copyright (C) 2021, 2022, 2023, 2024 Igalia S.L.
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
#include "RenderSVGResourceClipper.h"

#include "ContainerNodeInlines.h"
#include "ElementIterator.h"
#include "FrameView.h"
#include "HitTestRequest.h"
#include "HitTestResult.h"
#include "ReferencedSVGResources.h"
#include "RenderLayerInlines.h"
#include "RenderSVGDOMUpdates.h"
#include "RenderSVGResourceClipperInlines.h"
#include "RenderSVGShape.h"
#include "RenderSVGText.h"
#include "RenderView.h"
#include "SVGClipPathElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGUseElement.h"
#include "SVGVisitedRendererTracking.h"
#include "StyleComputedStyle.h"
#include "StyleTransformResolver.h"
#include <WebCore/SVGResourceStageClients.h>
#include <WebCore/SVGResourceStageState.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSVGResourceClipper);

RenderSVGResourceClipper::RenderSVGResourceClipper(SVGClipPathElement& element, Style::ComputedStyle&& style)
    : RenderSVGResourceContainer(Type::SVGResourceClipper, element, WTF::move(style))
{
    ASSERT(isRenderSVGResourceClipper());
}

RenderSVGResourceClipper::~RenderSVGResourceClipper() = default;

// Forwarding members: the original signatures stay here (vtable slots and every caller outside the halves). The bodies
// are the <name>Implementation members, defined in paint/g5/svg-res/RenderSVGResourceClipperPaint.cpp and reached
// through the typed families of rendering/stage/svg-res/SVGResourceStageClients.h.

RefPtr<SVGGraphicsElement> RenderSVGResourceClipper::shouldApplyPathClipping() const
{
    return svgResourcePaintClient(*this).shouldApplyPathClipping(*this);
}

bool RenderSVGResourceClipper::hitTestClipContent(const FloatRect& objectBoundingBox, const LayoutPoint& nodeAtPoint)
{
    static NeverDestroyed<SVGVisitedRendererTracking::VisitedSet> s_visitedSet;

    SVGVisitedRendererTracking recursionTracking(s_visitedSet);
    if (recursionTracking.isVisiting(*this))
        return false;

    SVGVisitedRendererTracking::Scope recursionScope(recursionTracking, *this);

    auto point = nodeAtPoint;

    // If this <clipPath> has its own clip-path, the original target must also fall inside the
    // nested clip region. objectBoundingBox units inside the nested clipPath resolve against
    // the original referencing element's bounding box (passed in here), not this clipper's OBB.
    if (CheckedPtr nestedClipper = svgClipperResourceFromStyle()) {
        if (!nestedClipper->hitTestClipContent(objectBoundingBox, nodeAtPoint))
            return false;
    }

    if (clipPathUnits() == SVGUnitTypes::SVG_UNIT_TYPE_OBJECTBOUNDINGBOX) {
        AffineTransform applyTransform;
        applyTransform.translate(objectBoundingBox.location());
        applyTransform.scale(objectBoundingBox.size());
        point = LayoutPoint(applyTransform.inverse().value_or(AffineTransform()).mapPoint(point));
    }

    // Iterate children directly and call nodeAtPoint() on each, rather than using
    // layer()->hitTest(). The layer hit test infrastructure does not work for children
    // inside <clipPath> because they are inside a RenderSVGHiddenContainer, where
    // fragment collection and ancestor offset computation produce incorrect results.
    // For transformed children (with or without layers), inverse-map the point through
    // the child's SVG transform before testing.
    constexpr OptionSet<HitTestRequest::Type> hitType { HitTestRequest::Type::SVGClipContent, HitTestRequest::Type::DisallowUserAgentShadowContent };
    for (CheckedPtr child = lastChild(); child; child = child->previousSibling()) {
        auto* svgChild = dynamicDowncast<RenderSVGModelObject>(*child);
        if (!svgChild)
            continue;

        auto testPoint = point;
        if (svgChild->isTransformed()) {
            // Compute the child's SVG transform and inverse-map the point.
            // For non-layer children, localTransform() is already populated.
            // For layer children, localTransform() is not maintained, so compute it.
            AffineTransform childTransform;
            if (svgChild->hasLayer()) {
                TransformationMatrix tm;
                auto referenceBoxRect = svgChild->transformReferenceBoxRect(svgChild->style());
                svgChild->applyTransform(tm, svgChild->style(), referenceBoxRect, Style::TransformResolver::allTransformOperations);
                childTransform = tm.toAffineTransform();
            } else
                childTransform = svgChild->localTransform();

            auto inverseTransform = childTransform.inverse();
            if (!inverseTransform)
                continue;
            testPoint = LayoutPoint(inverseTransform->mapPoint(FloatPoint(point)));
        }

        HitTestLocation testHitTestLocation(testPoint);
        HitTestResult result(testPoint);
        auto accumulatedOffset = toLayoutPoint(toLayoutSize(svgChild->nominalSVGLayoutLocation()) - toLayoutSize(svgChild->currentSVGLayoutLocation()));
        if (child->nodeAtPoint(hitType, result, testHitTestLocation, accumulatedOffset, HitTestAction::Foreground))
            return true;
    }
    return false;
}

FloatRect RenderSVGResourceClipper::resourceBoundingBox(const RenderObject& object, RepaintRectCalculation repaintRectCalculation)
{
    static NeverDestroyed<SVGVisitedRendererTracking::VisitedSet> s_visitedSet;

    SVGVisitedRendererTracking recursionTracking(s_visitedSet);
    auto targetBoundingBox = object.objectBoundingBox();
    if (recursionTracking.isVisiting(*this))
        return targetBoundingBox;

    SVGVisitedRendererTracking::Scope recursionScope(recursionTracking, *this);

    auto clipContentRepaintRect = calculateClipContentRepaintRect(protect(clipPathElement()), repaintRectCalculation);
    if (clipPathUnits() == SVGUnitTypes::SVG_UNIT_TYPE_OBJECTBOUNDINGBOX) {
        AffineTransform contentTransform;
        contentTransform.translate(targetBoundingBox.location());
        contentTransform.scale(targetBoundingBox.size());
        return contentTransform.mapRect(clipContentRepaintRect);
    }

    return clipContentRepaintRect;
}

void RenderSVGResourceClipper::updateFromStyle()
{
    updateHasSVGTransformFlags();
}

void RenderSVGResourceClipper::applyTransform(TransformationMatrix& transform, const Style::ComputedStyle& style, const FloatRect& boundingBox, OptionSet<Style::TransformResolverOption> options) const
{
    ASSERT(document().settings().layerBasedSVGEngineEnabled());
    applySVGTransform(transform, protect(clipPathElement()), style, boundingBox, std::nullopt, std::nullopt, options);
}

bool RenderSVGResourceClipper::needsHasSVGTransformFlags() const
{
    return protect(clipPathElement())->hasTransformRelatedAttributes();
}

void RenderSVGResourceClipper::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderSVGHiddenContainer::styleDidChange(diff, oldStyle);

    // Ensure that descendants with layers are rooted within our layer.
    if (hasLayer())
        layer()->setIsOpportunisticStackingContext(true);
}

void RenderSVGResourceClipper::clearCacheBeforeLayout()
{
    m_cachedPathClip = std::nullopt;
    m_cachedPathClipRenderer = nullptr;
}

}

