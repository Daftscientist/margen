// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "FilterPainter.h"

#include "RenderElement.h"

namespace WebCore {

static FilterPainter* installedPainter;

void FilterPainter::install(FilterPainter& painter)
{
    installedPainter = &painter;
}

FilterPainter* FilterPainter::installed()
{
    return installedPainter;
}

bool isIdentityFilter(const RenderElement& renderer, const Style::Filter& filter)
{
    if (filter.hasFilterThatShouldBeRestrictedBySecurityOrigin())
        return false;

    for (auto& value : filter) {
        auto isIdentity = WTF::switchOn(value,
            [&](const Style::FilterReference& filterReference) {
                return installedPainter && installedPainter->isIdentity(renderer, filterReference);
            },
            [](const auto& filterFunction) {
                return filterFunction->isIdentity();
            }
        );
        if (!isIdentity)
            return false;
    }

    return true;
}

} // namespace WebCore
