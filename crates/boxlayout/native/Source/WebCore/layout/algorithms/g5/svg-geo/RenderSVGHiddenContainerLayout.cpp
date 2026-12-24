/*
 * Copyright (C) 2007 Eric Seidel <eric@webkit.org>
 * Copyright (c) 2022 Igalia S.L.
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

// RenderSVGHiddenContainer's layout half (G5 S1A and S2A): laying out the children of a container that does not paint.
// These are RenderSVGHiddenContainer member definitions moved here unchanged from rendering/svg/RenderSVGHiddenContainer.cpp, which forwards to them through
// IntegratedSvgGeometryLayout (layout/algorithms/g5/svg-geo/SvgGeometryLayoutFamily.cpp), where each
// forwarded member is RenderSVGHiddenContainer::<name>Implementation.

#include "config.h"
#include "RenderSVGHiddenContainer.h"

#include "RenderLayer.h"
#include "VisibleRectContext.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

void RenderSVGHiddenContainer::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());

    layoutChildren();
    clearNeedsLayout();    
}

} // namespace WebCore
