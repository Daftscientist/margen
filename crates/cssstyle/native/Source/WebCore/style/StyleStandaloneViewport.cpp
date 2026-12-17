// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleStandaloneViewport.h"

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
    return screenAtom();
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
    scope.setStandaloneEnvironment(makeUnique<StandaloneStyleEnvironment>(viewport));

    // The resolvers take their media query evaluator (and so the media type) when they are created: rebuild them, which
    // also evaluates every media query again. Styles computed so far measured the old viewport.
    scope.didChangeStyleSheetEnvironment();
    scope.evaluateMediaQueriesForViewportChange();
    scope.discardRendererFreeComputedStyles();
    return true;
}

const StyleEnvironment* styleEnvironmentFor(const Document& document)
{
    if (auto* environment = document.styleEnvironment())
        return environment;
    return documentScope(document).standaloneEnvironment();
}

bool hasViewport(const Document& document)
{
    return document.frameView() || (!document.hasHost() && documentScope(document).standaloneEnvironment());
}

} // namespace WebCore::Style
