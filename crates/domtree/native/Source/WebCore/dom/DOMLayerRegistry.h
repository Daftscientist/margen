// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <wtf/Forward.h>

namespace WebCore {

class DOMAnimationLayer;
class DOMMarkupLayer;
class DOMRenderLayer;
class DOMStyleLayer;
class Document;
class DocumentLayoutQueries;
class ElementNamespaceProvider;
class LinkLoadingService;

// G3 D1: the upper layers (style, render, animation, markup, namespaces such as SVG) attach to the DOM
// through providers registered here. Until a layer registers, the accessors return the null
// implementations in DOMLayerRegistry.cpp, which give today's "no style / no renderer" results.
// Registration is explicit (registerEngineDOMLayers() in page/EngineDOMLayers.cpp, crate shims), never a
// static initialiser. Providers are set once and read without locking afterwards.
class DOMLayerRegistry {
public:
    static DOMStyleLayer& style();
    static DOMRenderLayer& render();
    static DOMAnimationLayer& animation();
    static DOMMarkupLayer& markup();
    static ElementNamespaceProvider* namespaceProvider(const AtomString& namespaceURI); // null: unknown namespace
    static LinkLoadingService& linkLoading(); // G3 Z2 M1: the link loader behind HTMLLinkElement; the null service never loads

    static void registerStyleLayer(DOMStyleLayer&);
    static void registerRenderLayer(DOMRenderLayer&);
    // What answers a document's layout questions while no render layer is registered: a layout that needs no render tree. The
    // provider returns null for a document it does not lay out, which then gets the null answers. A render layer, once
    // registered, answers for every document and the provider is not asked.
    using LayoutQueriesProvider = DocumentLayoutQueries* (*)(Document&);
    static void registerLayoutQueries(LayoutQueriesProvider);
    static void registerAnimationLayer(DOMAnimationLayer&);
    static void registerMarkupLayer(DOMMarkupLayer&);
    static void registerNamespaceProvider(const AtomString& namespaceURI, ElementNamespaceProvider&);
    static void registerLinkLoading(LinkLoadingService&);
};

// Defined by the layer that implements each interface (IS, IR, AN, MD, SV). P0 defines them as no-ops in
// DOMLayerRegistry.cpp; each implementer package deletes its no-op in the P0b commit that adds the real
// definition, so the link sees exactly one definition at any time.
void registerStyleLayer();
void registerRenderLayer();
void registerAnimationLayer();
void registerMarkupLayer();
void registerSVGNamespace();
void registerLinkLoading(); // loader/LinkLoader.cpp

} // namespace WebCore
