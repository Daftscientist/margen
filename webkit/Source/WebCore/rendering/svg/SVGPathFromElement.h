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

#pragma once

namespace WebCore {

class SVGElement;
class Path;

// The path of a shape element: svg/SVGShapePath.h (shapeElementPath), whose circle, ellipse and rect shapes come back here (pathFromStyledShapeElement) through the render layer.
Path pathFromGraphicsElement(const SVGElement&);
// circle, ellipse and rect: their geometry is the renderer's computed style. Empty for any other element, and without a renderer.
Path pathFromStyledShapeElement(const SVGElement&);

} // namespace WebCore
