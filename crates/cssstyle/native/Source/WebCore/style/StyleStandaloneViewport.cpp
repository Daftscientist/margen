// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleStandaloneViewport.h"

#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"

#include "CommonAtomStrings.h"
#include "Document.h"
#include "PaginationValues.h"
#include "StyleDocumentScope.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore::Style {

WTF_MAKE_TZONE_ALLOCATED_IMPL(StandaloneStyleEnvironment);

AtomString StandaloneStyleEnvironment::mediaType() const
{
    return m_viewport.mediaType == StandaloneMediaType::Print ? printAtom() : screenAtom();
}

std::optional<PointerCharacteristics> StandaloneStyleEnvironment::primaryPointingDevice() const
{
    if (!m_viewport.primaryPointer)
        return std::nullopt;
    return m_viewport.primaryPointer->accuracy;
}

OptionSet<PointerCharacteristics> StandaloneStyleEnvironment::allPointingDevices() const
{
    OptionSet<PointerCharacteristics> accuracies;
    for (auto& pointer : { m_viewport.primaryPointer, m_viewport.secondPointer }) {
        if (pointer)
            accuracies.add(pointer->accuracy);
    }
    return accuracies;
}

bool StandaloneStyleEnvironment::hoverSupportedByAnyAvailablePointingDevice() const
{
    return hoverSupportedByPrimaryPointingDevice() || (m_viewport.secondPointer && m_viewport.secondPointer->canHover);
}

const Pagination& StandaloneStyleEnvironment::viewPagination() const
{
    static NeverDestroyed<Pagination> unpaginated;
    return unpaginated.get();
}

bool setStandaloneViewport(Document& document, const StandaloneViewport& viewport)
{
    if (document.hasHost())
        return false;

    auto& scope = documentScope(document);
    if (auto* environment = scope.standaloneEnvironment(); environment && environment->viewport() == viewport)
        return true;
    document.setHostlessStyleEnvironment(makeUnique<StandaloneStyleEnvironment>(viewport));

    // The initial style (the style the root element inherits from) carries the page zoom and the device scale factor.
    document.invalidateCachedInitialStyle();
    // The resolvers take their media query evaluator (and so the media type) when they are created: rebuild them, which
    // also evaluates every media query again (width, colour scheme, resolution...). Styles computed so far measured the
    // old environment.
    scope.didChangeStyleSheetEnvironment();
    scope.evaluateMediaQueriesForViewportChange();
    scope.discardRendererFreeComputedStyles();
    // matchMedia() lists measure the new environment too, and those whose answer changed fire their change event now,
    // as a browser fires them when its window is resized or its colour scheme changes.
    DOMLayerRegistry::style().evaluateMediaQueries(document);
    return true;
}

const StyleEnvironment* styleEnvironmentFor(const Document& document)
{
    // The host's, or the standalone one a document without a host was given.
    return document.styleEnvironment();
}

bool hasViewport(const Document& document)
{
    return document.frameView() || documentScope(document).standaloneEnvironment();
}

const StandaloneViewport* standaloneViewportOf(const Document& document)
{
    auto* environment = documentScope(document).standaloneEnvironment();
    return environment ? &environment->viewport() : nullptr;
}

float standaloneMediaQueryZoom(const Document& document)
{
    auto* environment = documentScope(document).standaloneEnvironment();
    if (!environment || environment->isPrinting())
        return 1;
    return environment->pageZoomFactor();
}

} // namespace WebCore::Style
