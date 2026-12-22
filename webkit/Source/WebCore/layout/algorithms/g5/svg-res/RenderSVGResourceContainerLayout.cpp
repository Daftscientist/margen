/*
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 * Copyright (c) 2023, 2024 Igalia S.L.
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

// RenderSVGResourceContainer's layout half (G5 S1B): the layout of a resource container: clear the caches, lay out the
// children, repaint the clients. These are RenderSVGResourceContainer member definitions moved here unchanged from
// rendering/svg/RenderSVGResourceContainer.cpp, which keeps the resource id and its registration, style changes and the
// repainting of the clients. The members that file forwards are defined here as
// RenderSVGResourceContainer::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "RenderSVGResourceContainer.h"

#include "ContainerNodeInlines.h"
#include "RenderLayer.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderSVGModelObjectInlines.h"
#include "RenderSVGRoot.h"
#include "SVGDOMNamespace.h"
#include "SVGElementTypeHelpers.h"
#include "SVGResourceElementClient.h"
#include "SVGVisitedElementTracking.h"
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

void RenderSVGResourceContainer::layoutImplementation()
{
    clearCacheBeforeLayout();
    RenderSVGHiddenContainer::layout();
    repaintAllClients();
}

} // namespace WebCore
