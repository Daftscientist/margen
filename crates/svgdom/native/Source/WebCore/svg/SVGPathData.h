// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
#pragma once

#include <optional>
#include <wtf/Vector.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class SVGPathByteStream;

// One command of path data, as the path data API of SVG 2 writes it (https://svgwg.org/specs/paths/#InterfaceSVGPathData):
// the letter of the command ("M", "l", "A") and its numbers.
struct SVGPathSegment {
    String type;
    Vector<double> values;
};

struct SVGPathDataSettings {
    // Whether the commands are reduced to absolute M, L, C and Z.
    bool normalize { false };
};

// The commands of the path. Data with an error gives the commands before it.
Vector<SVGPathSegment> segmentsFromPathByteStream(const SVGPathByteStream&, bool normalize);

// The path data of these commands. The first one that is not valid (an unknown letter, another count of numbers than the
// command has, a number that is not finite, a path that does not start with a moveto) ends the path.
SVGPathByteStream pathByteStreamFromSegments(const Vector<SVGPathSegment>&);

} // namespace WebCore
