// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore {

class FloatRect;
class Path;
class SVGElement;

namespace Style {
class ComputedStyle;
}

// The path of a shape element (circle, ellipse, line, path, polygon, polyline, rect, use) in its own coordinate system; empty for any other
// element. The path, line, polygon, polyline and use shapes come from the element's own attributes (this file's own code); circle, ellipse and
// rect come from the computed CSS geometry properties of the element's renderer, so they are asked of the render layer
// (DOMSVGRenderLayer::styledShapePath), and are empty without a renderer. Moved from rendering/svg/SVGPathFromElement.cpp (G3 Z2): SVGGraphicsElement::toClipPath
// and SVGAnimateMotionElement::updateAnimationPath are svg/ code and must not call into rendering/.
Path shapeElementPath(const SVGElement&);

// The path of a circle, ellipse or rect element with the geometry properties of `style` (cx, r, width, ...); empty for any other element.
Path styledShapeElementPath(const SVGElement&, const Style::ComputedStyle&);

// The same path made of lines and curves only, for what is measured along it: text, dashes, motion. A paint backend measures the
// ellipse that Path keeps as one segment in another way than curves, and then a circle does not agree with the same arcs of a <path>.
Path outlineOfShapeElement(const SVGElement&);
Path outlineOfEllipse(const FloatRect&);

// The path of a shape element that has no renderer: it is not displayed, or the program has no render layer. A circle, ellipse and rect
// take their geometry from the element's computed style, or from its attributes where there is no style either.
Path shapeElementPathWithoutRenderer(const SVGElement&);

} // namespace WebCore
