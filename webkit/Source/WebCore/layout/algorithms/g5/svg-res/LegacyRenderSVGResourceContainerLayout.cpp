/*
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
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

// LegacyRenderSVGResourceContainer's layout half (G5 S2B): the layout of a legacy resource container. These are
// LegacyRenderSVGResourceContainer member definitions moved here unchanged from
// rendering/svg/legacy/LegacyRenderSVGResourceContainer.cpp, which keeps the resource id and registration, the client
// lists, invalidation of the clients and their layers. The members that file forwards are defined here as
// LegacyRenderSVGResourceContainer::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "LegacyRenderSVGResourceContainer.h"

#include "ContainerNodeInlines.h"
#include "LegacyRenderSVGModelObjectInlines.h"
#include "LegacyRenderSVGRoot.h"
#include "LocalFrameViewBase.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "SVGDOMNamespace.h"
#include "SVGElementTypeHelpers.h"
#include "SVGGraphicsElement.h"
#include "SVGRenderingContext.h"
#include "SVGResourcesCache.h"
#include <wtf/InlineWeakPtr.h>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

void LegacyRenderSVGResourceContainer::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    // Invalidate all resources if our layout changed.
    if (selfNeedsClientInvalidation())
        LegacyRenderSVGRoot::addResourceForClientInvalidation(this);

    LegacyRenderSVGHiddenContainer::layout();
}

} // namespace WebCore
