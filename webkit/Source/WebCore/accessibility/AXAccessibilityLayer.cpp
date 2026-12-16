// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AXAccessibilityLayer.h"

#include "AXObjectCache.h"
#include "AccessibilityObject.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

std::unique_ptr<AXNotificationSink> AXAccessibilityLayer::createSink(Document& document, AccessibilityRuntimeHost& host)
{
    return AXObjectCache::create(document, host);
}

String AXAccessibilityLayer::textForRange(const VisiblePositionRange& range) const
{
    return AccessibilityObject::stringForVisiblePositionRange(range);
}

AccessibilityLayer& axtreeLayer()
{
    static NeverDestroyed<AXAccessibilityLayer> layer;
    return layer.get();
}

} // namespace WebCore
