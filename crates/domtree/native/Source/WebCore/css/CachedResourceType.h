// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>
#include <wtf/OptionSet.h>

namespace WebCore {

enum class CachedResourceType : uint8_t {
    MainResource,
    ImageResource,
    JSON,
    CSSStyleSheet,
    Script,
    FontResource,
    SVGFontResource,
    MediaResource,
#if ENABLE(MODEL_ELEMENT)
    EnvironmentMapResource,
    ModelResource,
#endif
    RawResource,
    Icon,
    Beacon,
    Ping,
#if ENABLE(XSLT)
    XSLStyleSheet,
#endif
    LinkPrefetch,
#if ENABLE(VIDEO)
    TextTrackResource,
#endif
#if ENABLE(APPLICATION_MANIFEST)
    ApplicationManifest,
#endif
    SVGDocumentResource,
    LastType = SVGDocumentResource,
};

} // namespace WebCore
