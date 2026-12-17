// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "EngineDOMLayers.h"

#include "CrossOriginAccessControl.h"
#include "DOMLayerRegistry.h"
#include "HTMLMetaCharsetParser.h"
#include "ProcessWarming.h"
#include "RenderEditingNotifications.h"
#include <mutex>

namespace WebCore {

// G3 D1/O6: the integrated engine registers every upper layer with the DOM once, explicitly (no static
// initialisers). Called from the composition root (Margen::composeEngine(), before the first Page, so that documents
// created without a Page see the real layers), from Page::Page and from PageRuntimeServicesProvider::registerOnce().
void registerEngineDOMLayers()
{
    static std::once_flag onceFlag;
    std::call_once(onceFlag, [] {
        // The namespace providers are keyed by the interned namespace URIs (SVGNames::svgNamespaceURI), which exist only
        // after the names are initialised: an entry before the first Page (the composition root's call) needs them too.
        // Initialisation is idempotent (LocalFrame repeats it).
        ProcessWarming::initializeNames();
        registerStyleLayer();
        registerRenderLayer();
        registerAnimationLayer();
        registerMarkupLayer();
        registerLinkLoading();
        registerCrossOriginAccessControl();
        registerHTMLMetaCharsetParser();
        registerSVGNamespace();
        registerEditorRenderNotifications();
    });
}

} // namespace WebCore
