/*
 * Copyright (C) Research In Motion Limited 2011. All rights reserved.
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
#include "SVGShapePath.h"

#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "DOMSVGLayers.h"
#include "DOMStyleLayer.h"
#include "NodeName.h"
#include "Path.h"
#include "SVGCircleElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGEllipseElement.h"
#include "SVGLengthContext.h"
#include "SVGLineElement.h"
#include "SVGNames.h"
#include "SVGPathElement.h"
#include "SVGPoint.h"
#include "SVGPointList.h"
#include "SVGPolygonElement.h"
#include "SVGPolylineElement.h"
#include "SVGRectElement.h"
#include "SVGUseElement.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {

static Path pathFromCircleElement(const SVGCircleElement& element, const Style::ComputedStyle& style)
{
    Path path;
    auto usedZoom = style.usedZoomForLength();
    SVGLengthContext lengthContext(&element);
    float r = lengthContext.valueForLength(style.r(), usedZoom);
    if (r > 0) {
        float cx = lengthContext.valueForLength(style.cx(), usedZoom, SVGLengthMode::Width);
        float cy = lengthContext.valueForLength(style.cy(), usedZoom, SVGLengthMode::Height);
        path.addEllipseInRect(FloatRect(cx - r, cy - r, r * 2, r * 2));
    }
    return path;
}

static Path pathFromEllipseElement(const SVGEllipseElement& element, const Style::ComputedStyle& style)
{
    SVGLengthContext lengthContext(&element);

    // Per SVG 2 §10.4: an `auto` value for either rx or ry is converted to the
    // used value of the other property. If both are auto, both used values are 0.
    auto& rxStyle = style.rx();
    auto& ryStyle = style.ry();
    if (rxStyle.isAuto() && ryStyle.isAuto())
        return { };

    auto usedZoom = style.usedZoomForLength();

    float rx, ry;
    if (rxStyle.isAuto())
        rx = ry = lengthContext.valueForLength(ryStyle, usedZoom, SVGLengthMode::Height);
    else if (ryStyle.isAuto())
        ry = rx = lengthContext.valueForLength(rxStyle, usedZoom, SVGLengthMode::Width);
    else {
        rx = lengthContext.valueForLength(rxStyle, usedZoom, SVGLengthMode::Width);
        ry = lengthContext.valueForLength(ryStyle, usedZoom, SVGLengthMode::Height);
    }

    if (rx <= 0 || ry <= 0)
        return { };

    Path path;
    float cx = lengthContext.valueForLength(style.cx(), usedZoom, SVGLengthMode::Width);
    float cy = lengthContext.valueForLength(style.cy(), usedZoom, SVGLengthMode::Height);
    path.addEllipseInRect(FloatRect(cx - rx, cy - ry, rx * 2, ry * 2));
    return path;
}

static Path pathFromRectElement(const SVGRectElement& element, const Style::ComputedStyle& style)
{
    auto usedZoom = style.usedZoomForLength();
    SVGLengthContext lengthContext(&element);
    auto size = FloatSize {
        lengthContext.valueForLength(style.width(), usedZoom, SVGLengthMode::Width),
        lengthContext.valueForLength(style.height(), usedZoom, SVGLengthMode::Height)
    };

    if (size.isEmpty())
        return { };

    auto location = FloatPoint {
        lengthContext.valueForLength(style.x(), usedZoom, SVGLengthMode::Width),
        lengthContext.valueForLength(style.y(), usedZoom, SVGLengthMode::Height)
    };

    auto radii = FloatSize {
        lengthContext.valueForLength(style.rx(), usedZoom, SVGLengthMode::Width),
        lengthContext.valueForLength(style.ry(), usedZoom, SVGLengthMode::Height)
    };

    // Per SVG spec: if one of radii.x() and radii.y() is auto or negative, then the other corner
    // radius value is used. If both are auto or negative, then they are both set to 0.
    if (style.rx().isAuto() || radii.width() < 0)
        radii.setWidth(std::max(0.f, radii.height()));
    if (style.ry().isAuto() || radii.height() < 0)
        radii.setHeight(std::max(0.f, radii.width()));

    Path path;
    if (radii.width() <= 0 && radii.height() <= 0) {
        path.addRect({ location, size });
        return path;
    }

    // The used values of ‘rx’ and 'ry' for a ‘rect’ are never more than 50% of the used
    // value of width for the same shape.
    radii.constrainedBetween(radii, size / 2);

    // FIXME: We currently enforce using beziers here, as at least on CoreGraphics/Lion, as
    // the native method uses a different line dash origin, causing svg/custom/dashOrigin.svg to fail.
    // See bug https://bugs.webkit.org/show_bug.cgi?id=79932 which tracks this issue.
    path.addRoundedRect(FloatRect { location, size }, radii, PathRoundedRect::Strategy::PreferBezier);
    return path;
}

Path styledShapeElementPath(const SVGElement& element, const Style::ComputedStyle& style)
{
    switch (element.tagQName().nodeName()) {
    case ElementNames::SVG::circle:
        return pathFromCircleElement(uncheckedDowncast<SVGCircleElement>(element), style);
    case ElementNames::SVG::ellipse:
        return pathFromEllipseElement(uncheckedDowncast<SVGEllipseElement>(element), style);
    case ElementNames::SVG::rect:
        return pathFromRectElement(uncheckedDowncast<SVGRectElement>(element), style);
    default:
        break;
    }

    return { };
}

static Path pathFromLineElement(const SVGLineElement& element)
{
    Path path;
    SVGLengthContext lengthContext(&element);
    path.moveTo(FloatPoint(element.x1().value(lengthContext), element.y1().value(lengthContext)));
    path.addLineTo(FloatPoint(element.x2().value(lengthContext), element.y2().value(lengthContext)));
    return path;
}

static Path pathFromPathElement(const SVGPathElement& element)
{
    return element.path();
}

static Path pathFromPolygonElement(const SVGPolygonElement& element)
{
    auto& points = element.points().items();
    if (points.isEmpty())
        return { };

    Path path;
    path.moveTo(points.first()->value());

    unsigned size = points.size();
    for (unsigned i = 1; i < size; ++i)
        path.addLineTo(points.at(i)->value());

    path.closeSubpath();
    return path;
}

static Path pathFromPolylineElement(const SVGPolylineElement& element)
{
    auto& points = element.points().items();
    if (points.isEmpty())
        return { };

    Path path;
    path.moveTo(points.first()->value());

    unsigned size = points.size();
    for (unsigned i = 1; i < size; ++i)
        path.addLineTo(points.at(i)->value());
    return path;
}

static Path pathFromUseElement(const SVGUseElement& element)
{
    RefPtr clipChildElement = element.clipChild();
    if (!clipChildElement)
        return { };

    SVGLengthContext lengthContext(&element);
    auto x = element.x().value(lengthContext);
    auto y = element.y().value(lengthContext);

    auto path = shapeElementPath(*clipChildElement.get());
    if (x || y)
        path.translate(FloatSize(x, y));

    return path;
}

Path shapeElementPath(const SVGElement& element)
{
    switch (element.tagQName().nodeName()) {
    case ElementNames::SVG::circle:
    case ElementNames::SVG::ellipse:
    case ElementNames::SVG::rect:
        return DOMLayerRegistry::render().svg().styledShapePath(element);
    case ElementNames::SVG::line:
        return pathFromLineElement(uncheckedDowncast<SVGLineElement>(element));
    case ElementNames::SVG::path:
        return pathFromPathElement(uncheckedDowncast<SVGPathElement>(element));
    case ElementNames::SVG::polygon:
        return pathFromPolygonElement(uncheckedDowncast<SVGPolygonElement>(element));
    case ElementNames::SVG::polyline:
        return pathFromPolylineElement(uncheckedDowncast<SVGPolylineElement>(element));
    case ElementNames::SVG::use:
        return pathFromUseElement(uncheckedDowncast<SVGUseElement>(element));
    default:
        break;
    }

    return { };
}

// The shapes of SVG as the lines and curves that SVG 2 defines them by ("Basic shapes"), in its order. Path keeps a box or an
// ellipse as one segment, which only a paint backend can take apart and measure; these need none.

Path outlineOfEllipse(const FloatRect& box)
{
    auto radii = box.size() / 2;
    auto center = box.center();
    auto control = radii * (1 - Path::circleControlPoint());

    Path path;
    path.moveTo({ box.maxX(), center.y() });
    path.addBezierCurveTo({ box.maxX(), center.y() + control.height() }, { center.x() + control.width(), box.maxY() }, { center.x(), box.maxY() });
    path.addBezierCurveTo({ center.x() - control.width(), box.maxY() }, { box.x(), center.y() + control.height() }, { box.x(), center.y() });
    path.addBezierCurveTo({ box.x(), center.y() - control.height() }, { center.x() - control.width(), box.y() }, { center.x(), box.y() });
    path.addBezierCurveTo({ center.x() + control.width(), box.y() }, { box.maxX(), center.y() - control.height() }, { box.maxX(), center.y() });
    path.closeSubpath();
    return path;
}

static Path outlineOfRect(const FloatRect& rect, const FloatSize& radii)
{
    Path path;
    if (radii.isEmpty()) {
        path.moveTo(rect.location());
        path.addLineTo({ rect.maxX(), rect.y() });
        path.addLineTo({ rect.maxX(), rect.maxY() });
        path.addLineTo({ rect.x(), rect.maxY() });
        path.closeSubpath();
        return path;
    }

    // How far a curve's control point is from the corner.
    auto control = radii * Path::circleControlPoint();
    path.moveTo({ rect.x() + radii.width(), rect.y() });
    path.addLineTo({ rect.maxX() - radii.width(), rect.y() });
    path.addBezierCurveTo({ rect.maxX() - control.width(), rect.y() }, { rect.maxX(), rect.y() + control.height() }, { rect.maxX(), rect.y() + radii.height() });
    path.addLineTo({ rect.maxX(), rect.maxY() - radii.height() });
    path.addBezierCurveTo({ rect.maxX(), rect.maxY() - control.height() }, { rect.maxX() - control.width(), rect.maxY() }, { rect.maxX() - radii.width(), rect.maxY() });
    path.addLineTo({ rect.x() + radii.width(), rect.maxY() });
    path.addBezierCurveTo({ rect.x() + control.width(), rect.maxY() }, { rect.x(), rect.maxY() - control.height() }, { rect.x(), rect.maxY() - radii.height() });
    path.addLineTo({ rect.x(), rect.y() + radii.height() });
    path.addBezierCurveTo({ rect.x(), rect.y() + control.height() }, { rect.x() + control.width(), rect.y() }, { rect.x() + radii.width(), rect.y() });
    path.closeSubpath();
    return path;
}

// The same for a path that styledShapeElementPath() made.
static Path outlineOfStyledShape(const Path& path)
{
    auto* segment = path.singleSegmentIfExists();
    if (!segment)
        return path;
    return WTF::switchOn(segment->data(),
        [](const PathEllipseInRect& ellipse) { return outlineOfEllipse(ellipse.rect); },
        [](const PathRect& rect) { return outlineOfRect(rect.rect, { }); },
        [](const PathRoundedRect& rounded) { return outlineOfRect(rounded.roundedRect.rect(), rounded.roundedRect.radii().topLeft()); },
        [&](const auto&) { return path; }
    );
}

Path outlineOfShapeElement(const SVGElement& element)
{
    return outlineOfStyledShape(shapeElementPath(element));
}

static Path pathFromCircleAttributes(const SVGCircleElement& element)
{
    SVGLengthContext lengthContext(&element);
    auto r = element.r().value(lengthContext);
    if (r <= 0)
        return { };
    return outlineOfEllipse({ element.cx().value(lengthContext) - r, element.cy().value(lengthContext) - r, r * 2, r * 2 });
}

// `rx` and `ry` of an ellipse or a rect. One that is missing or negative is `auto`: it takes the value of the other.
template<typename ShapeElement> static FloatSize radiiFromAttributes(const ShapeElement& element, const SVGLengthContext& lengthContext)
{
    auto rx = element.hasAttributeWithoutSynchronization(SVGNames::rxAttr) ? element.rx().value(lengthContext) : -1;
    auto ry = element.hasAttributeWithoutSynchronization(SVGNames::ryAttr) ? element.ry().value(lengthContext) : -1;
    if (rx < 0)
        rx = std::max(0.f, ry);
    if (ry < 0)
        ry = rx;
    return { rx, ry };
}

static Path pathFromEllipseAttributes(const SVGEllipseElement& element)
{
    SVGLengthContext lengthContext(&element);
    auto radii = radiiFromAttributes(element, lengthContext);
    if (radii.isEmpty())
        return { };
    auto center = FloatPoint { element.cx().value(lengthContext), element.cy().value(lengthContext) };
    return outlineOfEllipse({ center - radii, radii * 2 });
}

static Path pathFromRectAttributes(const SVGRectElement& element)
{
    SVGLengthContext lengthContext(&element);
    auto rect = FloatRect { element.x().value(lengthContext), element.y().value(lengthContext), element.width().value(lengthContext), element.height().value(lengthContext) };
    if (rect.isEmpty())
        return { };
    return outlineOfRect(rect, radiiFromAttributes(element, lengthContext).shrunkTo(rect.size() / 2));
}

Path shapeElementPathWithoutRenderer(const SVGElement& element)
{
    auto name = element.tagQName().nodeName();
    if (name != ElementNames::SVG::circle && name != ElementNames::SVG::ellipse && name != ElementNames::SVG::rect)
        return shapeElementPath(element);

    // The style layer and not Element::computedStyle(): the document may have changed since the style was computed.
    auto resolvedStyle = [&] {
        return DOMLayerRegistry::style().resolveComputedStyle(const_cast<SVGElement&>(element), ResolveComputedStyleMode::Normal);
    };
    if (CheckedPtr style = element.isConnected() ? resolvedStyle() : nullptr)
        return outlineOfStyledShape(styledShapeElementPath(element, *style));

    switch (name) {
    case ElementNames::SVG::circle:
        return pathFromCircleAttributes(uncheckedDowncast<SVGCircleElement>(element));
    case ElementNames::SVG::ellipse:
        return pathFromEllipseAttributes(uncheckedDowncast<SVGEllipseElement>(element));
    default:
        return pathFromRectAttributes(uncheckedDowncast<SVGRectElement>(element));
    }
}

} // namespace WebCore
