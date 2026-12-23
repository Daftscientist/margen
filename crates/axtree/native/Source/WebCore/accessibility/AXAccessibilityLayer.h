// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// G7 S1 (docs/cut/G7-design.md): axtree's implementation of the accessibility layer. The composition root
// registers it (`registerAccessibilityLayer(axtreeLayer())`); the page runtime then creates the AX sink
// of a top document through the registry instead of constructing AXObjectCache itself.

#include <WebCore/AccessibilityLayer.h>

namespace WebCore {

class AXAccessibilityLayer final : public AccessibilityLayer {
public:
    // Constructs the document's AXObjectCache with the runtime host it is given. Null when accessibility is off.
    // (The page runtime asks only for documents in a frame; a document without one gets its cache from
    // attachDetachedAccessibility, AXDetachedRuntimeHost.h.)
    std::unique_ptr<AXNotificationSink> createSink(Document& topDocument, AccessibilityRuntimeHost&) final;
};

WEBCORE_EXPORT AccessibilityLayer& axtreeLayer();

} // namespace WebCore
