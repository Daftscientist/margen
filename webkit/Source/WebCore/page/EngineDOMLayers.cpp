// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "EngineDOMLayers.h"

#include "CachedResourceRequest.h"
#include "CrossOriginAccessControl.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentSecurityOrigin.h"
#include "HTMLMetaCharsetParser.h"
#include "ImageDecoder.h"
#include "PlatformRenderTheme.h"
#include "ProcessWarming.h"
#include "RenderAnimationServices.h"
#include "RenderEditingNotifications.h"
#include "RenderTreeTheme.h"
#include "ScrollbarTheme.h"
#include "SecurityOrigin.h"
#include "ThreadableBlobRegistry.h"
#include <mutex>
#include <wtf/MainThread.h>

namespace WebCore {

// Whether the live document with this origin is a secure context, for blob URLs whose origin is null (the blob
// registry, in resload, cannot see documents). Documents are only reachable on the main thread.
static std::optional<bool> secureContextOfDocumentWithOrigin(const SecurityOrigin& origin)
{
    if (!isMainThread())
        return std::nullopt;

    for (auto& document : Document::allDocuments()) {
        if (protect(document->securityOrigin())->isSameOriginAs(origin))
            return document->isSecureContext();
    }
    return std::nullopt;
}

static bool imageDecodersDecodeVideo()
{
    return ImageDecoder::supportsMediaType(ImageDecoder::MediaType::Video);
}

// G3 D1/O6: the integrated engine registers every upper layer with the DOM once, explicitly (no static
// initialisers). Called from the composition root (Margen::composeEngine(), before the first Page, so that documents
// created without a Page see the real layers), from Page::Page and from PageRuntimeServicesProvider::registerOnce().
void installRenderEditingServices(); // rendering/editing/RenderEditingServices.cpp
ScrollbarTheme& nativeScrollbarTheme(); // The platform's theme file, such as platform/adwaita/ScrollbarThemeAdwaita.cpp.

void registerEngineDOMLayers()
{
    static std::once_flag onceFlag;
    std::call_once(onceFlag, [] {
        // The namespace providers are keyed by the interned namespace URIs (SVGNames::svgNamespaceURI), which exist only
        // after the names are initialised: an entry before the first Page (the composition root's call) needs them too.
        // Initialisation is idempotent (LocalFrame repeats it).
        ProcessWarming::initializeNames();
        RenderTreeTheme::setThemeProvider([]() -> RenderTreeTheme& { return RenderTheme::singleton(); });
        ScrollbarTheme::setThemeProvider(nativeScrollbarTheme);
        registerStyleLayer();
        installRenderEditingServices();
        registerRenderLayer();
        registerAnimationLayer();
        // What the animation runtime asks of the render tree (box styles, layout, compositing, scroll geometry).
        registerRenderAnimationServices();
        registerMarkupLayer();
        registerLinkLoading();
        registerCrossOriginAccessControl();
        // The resource layer (resload) sits below documents and image decoders; it asks them through these.
        ThreadableBlobRegistry::setCreatorSecureContextLookup(secureContextOfDocumentWithOrigin);
        CachedResourceRequest::setVideoImageSupportCheck(imageDecodersDecodeVideo);
        registerHTMLMetaCharsetParser();
        registerSVGNamespace();
        registerEditorRenderNotifications();
    });
}

} // namespace WebCore
