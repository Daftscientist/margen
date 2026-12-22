// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G5 S1A and S2A. Small definitions that a tree file and its layout or paint half both use, declared once. They moved here
// unchanged from the renderer files that used to hold them as file-local definitions (RenderSVGRoot.cpp and
// LegacyRenderSVGRoot.cpp, RenderSVGPath.cpp and LegacyRenderSVGPath.cpp, SVGRenderingContext.cpp), so each half sees the
// same value or the same single instance.

#include "AffineTransform.h"
#include "SVGMarkerData.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

class LegacyRenderSVGResourceMarker;
class RenderSVGResourceMarker;

// The size of an svg root element that has no intrinsic width or height (CSS pixels). The tree half sizes the new
// renderer with it, the layout half falls back to it when it resolves the used size. Both engines use the same values.
constexpr int svgRootDefaultWidth = 300;
constexpr int svgRootDefaultHeight = 150;

// The marker that draws at a marker position of a path: the tree half measures it for the bounding box, the paint half
// draws it. One overload for each engine.
inline RenderSVGResourceMarker* NODELETE markerForType(SVGMarkerType type, RenderSVGResourceMarker* markerStart, RenderSVGResourceMarker* markerMid, RenderSVGResourceMarker* markerEnd)
{
    switch (type) {
    case SVGMarkerType::Start:
        return markerStart;
    case SVGMarkerType::Middle:
        return markerMid;
    case SVGMarkerType::End:
        return markerEnd;
    }

    ASSERT_NOT_REACHED();
    return 0;
}

inline LegacyRenderSVGResourceMarker* NODELETE markerForType(SVGMarkerType type, LegacyRenderSVGResourceMarker* markerStart, LegacyRenderSVGResourceMarker* markerMid, LegacyRenderSVGResourceMarker* markerEnd)
{
    switch (type) {
    case SVGMarkerType::Start:
        return markerStart;
    case SVGMarkerType::Middle:
        return markerMid;
    case SVGMarkerType::End:
        return markerEnd;
    }

    ASSERT_NOT_REACHED();
    return nullptr;
}

// The transformation of the content that is being rendered into a buffer (a mask, a clip, a pattern tile or a filter input).
// The tree half reads it to find the transformation to the outermost coordinate system, the paint half sets it while it renders
// the subtree. One instance for the whole program, so it is a function-local static of an inline function.
inline AffineTransform& NODELETE currentContentTransformation()
{
    static NeverDestroyed<AffineTransform> s_currentContentTransformation;
    return s_currentContentTransformation;
}

} // namespace WebCore
