// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/DocumentGeometry.h>
#include <WebCore/LayoutSize.h>
#include <memory>
#include <optional>
#include <wtf/Ref.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class Document;
class RenderStageServices;
class RenderTreeStageScope;

namespace Layout {

// Lays out the render tree of a document no browser shows, with the engine's own layout code: the layout half of every
// renderer (layout/algorithms/g5), LineLayout, and the frame view's layout driver.
//
// Renderers do not know that code. They ask the layout services of their document for it (rendering/stage), and bind to the
// services they find when they are created. So the services come first: create this object, then have the style composer build
// the document's render tree, then call layout(). Destroy the tree before this object, which shuts the services down.
//
// The composer drives layout: while it resolves style it lays out what a style depends on (the size of a query container, the
// place of an anchor). It finds this layout through the services too, so neither includes the other.
//
// In the whole engine every document gets these services, with those of painting and compositing, by itself
// (registerIntegratedRenderStageInstaller); there this class is not used.
class RenderTreeDocumentLayout final : public DocumentGeometry {
    WTF_MAKE_TZONE_ALLOCATED(RenderTreeDocumentLayout);
public:
    // Gives the document its layout services. Null when it has some already, or a render tree that was made without them.
    static std::unique_ptr<RenderTreeDocumentLayout> create(Document&);
    ~RenderTreeDocumentLayout() final;

    enum class Status : uint8_t {
        Ok,
        // The document has no render tree.
        NoRenderTree,
        // The tree has a box that cannot be laid out without a page or a painter; `detail` names it and why.
        Unsupported,
    };

    // Brings the styles, the render tree and the layout up to date with the document. Only what changed since the last call is
    // done again; the first time, that is everything.
    Status layout(String& detail);

    // The geometry of the last layout. There is none after a call to layout() that failed, while a box waits for layout because
    // the tree changed, or for the content of an element with content-visibility: hidden, which layout skips.
    std::optional<BoxGeometry> boxGeometry(const Node&) const final;
    Vector<Fragment> fragments(const Node&) const final;
    Vector<FloatRect> lineBoxes(const Node&) const final;
    Vector<FloatRect> clientRects(const Node&) const final;
    std::optional<ElementMetrics> elementMetrics(const Node&) const final;

    // The render tree with the geometry of every box, line of text and layer, written as WebKit's layout tests write it
    // (RenderTreeAsText). Null when there is no geometry.
    String dump() const;

private:
    explicit RenderTreeDocumentLayout(Document&);

    // Whether the last layout succeeded and no box waits for another one.
    bool hasCurrentLayout() const;
    bool isLaidOut(const Node&) const;

    const Ref<Document> m_document;
    const std::unique_ptr<RenderTreeStageScope> m_services;
    std::optional<IntSize> m_viewportSize;
    // What the last look for unsupported content found, and how often style had been resolved then.
    String m_unsupported;
    std::optional<unsigned> m_checkedStyleUpdates;
    bool m_isLaidOut { false };
};

} // namespace Layout
} // namespace WebCore
