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

// SVGResources's layout half (G5 S2B): the layout of the resources of a different SVG root. These are SVGResources
// member definitions moved here unchanged from rendering/svg/legacy/SVGResources.cpp, which keeps the set of resources
// of a renderer: building, setting, invalidating, cycles and the dump. The members that file forwards are defined here
// as SVGResources::<name>Implementation; the ones only this half calls keep their names.

#include "config.h"
#include "SVGDocument.h"
#include "SVGDOMNamespace.h"
#include "SVGDocument.h"
#include "SVGResources.h"

#include "Document.h"
#include "DocumentInlines.h"
#include "FilterOperation.h"
#include "IsolatedSVGDocumentContext.h"
#include "LegacyRenderSVGResourceClipperInlines.h"
#include "LegacyRenderSVGResourceContainerInlines.h"
#include "LegacyRenderSVGResourceFilterInlines.h"
#include "LegacyRenderSVGResourceMarkerInlines.h"
#include "LegacyRenderSVGResourceMaskerInlines.h"
#include "LegacyRenderSVGRoot.h"
#include "PathOperation.h"
#include "RenderElementInlines.h"
#include "SVGDocumentExtensions.h"
#include "SVGElementTypeHelpers.h"
#include "SVGFilterElement.h"
#include "SVGGradientElement.h"
#include "SVGMarkerElement.h"
#include "SVGNames.h"
#include "SVGPatternElement.h"
#include "SVGURIReference.h"
#include "Settings.h"
#include "StyleCachedImage.h"
#include <wtf/RobinHoodHashSet.h>
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

#if ENABLE(TREE_DEBUGGING)
#include <stdio.h>
#endif
#include <WebCore/SVGResourceStageClients.h>

namespace WebCore {

void SVGResources::layoutDifferentRootIfNeededImplementation(const RenderElement& resourcesClient)
{
    if (m_inLayoutForDifferentRoot)
        return;

    SetForScope inLayoutForDifferentRoot(m_inLayoutForDifferentRoot, true);
    const LegacyRenderSVGRoot* clientRoot = nullptr;

    auto layoutDifferentRootIfNeeded = [&](LegacyRenderSVGResourceContainer* container) {
        if (!container)
            return;

        auto* root = SVGRenderSupport::findTreeRootObject(*container);
        if (root->isInLayout())
            return;

        if (!clientRoot)
            clientRoot = SVGRenderSupport::findTreeRootObject(resourcesClient);

        if (clientRoot == root)
            return;

        container->layoutIfNeeded();
    };

    if (m_clipperFilterMaskerData) {
        layoutDifferentRootIfNeeded(m_clipperFilterMaskerData->clipper.get());
        layoutDifferentRootIfNeeded(m_clipperFilterMaskerData->masker.get());
        layoutDifferentRootIfNeeded(m_clipperFilterMaskerData->filter.get());
    }

    if (m_markerData) {
        layoutDifferentRootIfNeeded(m_markerData->markerStart.get());
        layoutDifferentRootIfNeeded(m_markerData->markerMid.get());
        layoutDifferentRootIfNeeded(m_markerData->markerEnd.get());
    }
}

} // namespace WebCore
