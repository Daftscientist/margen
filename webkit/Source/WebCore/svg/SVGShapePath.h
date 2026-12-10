// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

namespace WebCore {

class Path;
class SVGElement;

// The path of a shape element (circle, ellipse, line, path, polygon, polyline, rect, use) in its own coordinate system; empty for any other
// element. The path, line, polygon, polyline and use shapes come from the element's own attributes (this file's own code); circle, ellipse and
// rect come from the computed CSS geometry properties of the element's renderer, so they are asked of the render layer
// (DOMSVGRenderLayer::styledShapePath), and are empty without a renderer. Moved from rendering/svg/SVGPathFromElement.cpp (G3 Z2): SVGGraphicsElement::toClipPath
// and SVGAnimateMotionElement::updateAnimationPath are svg/ code and must not call into rendering/.
Path shapeElementPath(const SVGElement&);

} // namespace WebCore
