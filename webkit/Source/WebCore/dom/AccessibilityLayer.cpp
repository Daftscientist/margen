// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AccessibilityLayer.h"

#include <wtf/Assertions.h>

namespace WebCore {

static AccessibilityLayer* registeredLayer;

void registerAccessibilityLayer(AccessibilityLayer& layer)
{
    // Idempotent for the same layer (G6 O5 pattern); a second, different layer is a composition error.
    ASSERT(!registeredLayer || registeredLayer == &layer);
    registeredLayer = &layer;
}

AccessibilityLayer* accessibilityLayer()
{
    return registeredLayer;
}

static AccessibilityPageFreeOperations* registeredPageFreeOperations;

void registerAccessibilityPageFreeOperations(AccessibilityPageFreeOperations& operations)
{
    ASSERT(!registeredPageFreeOperations || registeredPageFreeOperations == &operations);
    registeredPageFreeOperations = &operations;
}

AccessibilityPageFreeOperations& accessibilityPageFreeOperations()
{
    // Margen::composeEngine registers pagerun's implementation before the first Page exists.
    ASSERT(registeredPageFreeOperations);
    return *registeredPageFreeOperations;
}

} // namespace WebCore
