/*
 * Copyright (C) 2007 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
#include "RenderSVGTextPath.h"

#include "ContainerNodeInlines.h"
#include "FloatQuad.h"
#include "RenderBlock.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderSVGInlineInlines.h"
#include "RenderSVGShape.h"
#include "SVGElementTypeHelpers.h"
#include "SVGGeometryElement.h"
#include "SVGInlineTextBox.h"
#include "SVGNames.h"
#include "SVGPathElement.h"
#include "SVGPathFromElement.h"
#include "SVGPathUtilities.h"
#include "SVGRootInlineBox.h"
#include "SVGTextPathElement.h"
#include "Settings.h"
#include "StyleTransformResolver.h"
#include "TransformationMatrix.h"
#include <ranges>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSVGTextPath);

RenderSVGTextPath::RenderSVGTextPath(SVGTextPathElement& element, Style::ComputedStyle&& style)
    : RenderSVGInline(Type::SVGTextPath, element, WTF::move(style))
{
    ASSERT(isRenderSVGTextPath());
}

RenderSVGTextPath::~RenderSVGTextPath() = default;

SVGTextPathElement& RenderSVGTextPath::textPathElement() const
{
    return downcast<SVGTextPathElement>(RenderSVGInline::graphicsElement());
}

// The path of the 'path' attribute, up to its first error. Empty when there is none, and then 'href' counts.
static Path pathFromAttribute(const SVGTextPathElement& element)
{
    auto data = element.pathData();
    return data.isEmpty() ? Path { } : buildPathFromString(data);
}

// The same line walked from its end to its start, subpath by subpath.
static Path reversedPath(const Path& path)
{
    struct Segment {
        PathElement::Type type;
        std::array<FloatPoint, 2> controlPoints;
        FloatPoint start;
    };
    struct Subpath {
        FloatPoint start;
        FloatPoint end;
        Vector<Segment> segments;
    };

    Vector<Subpath> subpaths;
    path.applyElements([&](const PathElement& element) {
        auto& points = element.points;
        if (element.type == PathElement::Type::MoveToPoint) {
            subpaths.append({ points[0], points[0], { } });
            return;
        }
        if (subpaths.isEmpty())
            return;

        auto& subpath = subpaths.last();
        auto start = subpath.end;
        switch (element.type) {
        case PathElement::Type::MoveToPoint:
            break;
        case PathElement::Type::AddLineToPoint:
            subpath.segments.append({ element.type, { }, start });
            subpath.end = points[0];
            break;
        case PathElement::Type::AddQuadCurveToPoint:
            subpath.segments.append({ element.type, { points[0] }, start });
            subpath.end = points[1];
            break;
        case PathElement::Type::AddCurveToPoint:
            subpath.segments.append({ element.type, { points[1], points[0] }, start });
            subpath.end = points[2];
            break;
        case PathElement::Type::CloseSubpath:
            if (start != subpath.start)
                subpath.segments.append({ PathElement::Type::AddLineToPoint, { }, start });
            subpath.end = subpath.start;
            break;
        }
    });

    Path result;
    for (auto& subpath : subpaths | std::views::reverse) {
        result.moveTo(subpath.end);
        for (auto& segment : subpath.segments | std::views::reverse) {
            if (segment.type == PathElement::Type::AddQuadCurveToPoint)
                result.addQuadCurveTo(segment.controlPoints[0], segment.start);
            else if (segment.type == PathElement::Type::AddCurveToPoint)
                result.addBezierCurveTo(segment.controlPoints[0], segment.controlPoints[1], segment.start);
            else
                result.addLineTo(segment.start);
        }
    }
    return result;
}

RefPtr<SVGGeometryElement> RenderSVGTextPath::targetElement() const
{
    if (!pathFromAttribute(textPathElement()).isEmpty())
        return nullptr;

    auto target = SVGURIReference::targetElementFromIRIString(textPathElement().href(), protect(textPathElement())->treeScopeForSVGReferences());
    return dynamicDowncast<SVGGeometryElement>(WTF::move(target.element));
}

Path RenderSVGTextPath::layoutPath() const
{
    auto path = pathOnLeftSide();
    return textPathElement().isOnRightSide() ? reversedPath(path) : path;
}

Path RenderSVGTextPath::pathOnLeftSide() const
{
    // This path is in the user space of the text already.
    if (auto path = pathFromAttribute(textPathElement()); !path.isEmpty())
        return path;

    RefPtr element = targetElement();
    if (!is<SVGGeometryElement>(element))
        return { };

    auto path = pathFromGraphicsElement(*element);

    // Spec:  The transform attribute on the referenced 'path' element represents a
    // supplemental transformation relative to the current user coordinate system for
    // the current 'text' element, including any adjustments to the current user coordinate
    // system due to a possible transform attribute on the current 'text' element.
    // http://www.w3.org/TR/SVG/text.html#TextPathElement
    if (CheckedPtr shapeRenderer = dynamicDowncast<RenderSVGShape>(element->renderer())) {
        auto transform = shapeRenderer->computeRendererTransform();
        if (!transform.isIdentity())
            path.transform(transform);
        return path;
    }

    path.transform(element->animatedLocalTransform());
    return path;
}

const SVGLengthValue& RenderSVGTextPath::startOffset() const
{
    return textPathElement().startOffset();
}

}
