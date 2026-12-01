// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ComputedStyleHandle.h"

#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"

namespace WebCore {

void ComputedStyleHandle::destroy(Style::ComputedStyle* style)
{
    DOMLayerRegistry::style().destroyComputedStyle(style);
}

} // namespace WebCore
