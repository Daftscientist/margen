// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/Path.h>
#include <wtf/text/AtomString.h>
#include <cstdint>
#include <optional>

namespace WebCore {

// G3 D2: per-layer state owned by a Document, a TreeScope or an element's rare data, created lazily by the
// provider of its layer. The lower object only knows this base and destroys it through the vtable.
// A layer that bridges legacy storage with slot resolvers must select legacy storage only while no resolver
// is installed. Existing resolvers return null for an absent slot; ensure resolvers create the slot through
// the layer's createDocumentExtension/createElementExtension and must return a non-null extension. Ensuring
// operations use the ensure resolver; queries must not create slots or fall back when a slot is absent.
class DocumentExtension {
public:
    virtual ~DocumentExtension();
    // G3 Z2 (Z36): whether the extension of slot Render owns a render tree (Document::hasRenderView(); the RenderView itself is reached
    // through renderViewOf() in the render layer).
    virtual bool hasRenderView() const { return false; }
};

enum class DocumentExtensionSlot : uint8_t { Style, Render, Animation, SVG, Count };

class TreeScope;

// Copied reference data only: URL identity stays with the style value, and no SVG element escapes.
struct SVGReferencePathData {
    AtomString fragment;
    std::optional<Path> path;
};

// G3 SV (P0b): the operations dom calls on the extension of slot SVG, so that dom needs no SVG header:
// Document::commonTeardown pauses SMIL animations, and ContainerNode's mutation hooks rebuild the elements that
// wait for a <use> target. The SVG namespace provider's extension implements them (SVGDocumentExtensions).
class SVGDocumentExtensionHooks : public DocumentExtension {
public:
    virtual void pauseAnimations() = 0;
    virtual void rebuildElements() = 0;
    // Same local-IRI/scoping and geometry rules as SVGURIReference + pathFromGraphicsElement.
    // Remote and missing targets keep their fragment/empty-path behavior; this does not fetch.
    virtual SVGReferencePathData resolveReferencePath(const String&, const TreeScope&) = 0;
};

class TreeScopeExtension {
public:
    virtual ~TreeScopeExtension();
};

enum class TreeScopeExtensionSlot : uint8_t { SVG, Count };

class ElementExtension {
public:
    virtual ~ElementExtension();
};

enum class ElementExtensionSlot : uint8_t { Animation, Count };

} // namespace WebCore
