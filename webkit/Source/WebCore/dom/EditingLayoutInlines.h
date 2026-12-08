// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DOMLayerRegistry.h>
#include <WebCore/DOMRenderLayer.h>
#include <WebCore/EditingLayoutQueries.h>

namespace WebCore {

// G3 ED: the line-box half of the editing model as the DOM half reaches it (decision O3 (b)).
inline EditingLayoutQueries& editingLayout()
{
    return DOMLayerRegistry::render().editingLayout();
}

} // namespace WebCore
