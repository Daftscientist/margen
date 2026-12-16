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
    // Constructs the AXObjectCache exactly as PageRuntimeServicesProvider::createAXSink does, then hands it
    // the runtime host. Null when accessibility is off or the document has no frame.
    std::unique_ptr<AXNotificationSink> createSink(Document& topDocument, AccessibilityRuntimeHost&) final;
    String textForRange(const VisiblePositionRange&) const final;
};

WEBCORE_EXPORT AccessibilityLayer& axtreeLayer();

} // namespace WebCore
