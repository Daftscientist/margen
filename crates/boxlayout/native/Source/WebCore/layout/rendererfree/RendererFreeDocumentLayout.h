// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/DocumentGeometry.h>
#include <WebCore/FloatRect.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/LayoutSize.h>
#include <wtf/CheckedPtr.h>
#include <wtf/HashMap.h>
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/Vector.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class Document;
class Element;
class Node;

namespace Layout {

class Box;
class ElementBox;
class InitialContainingBlock;
class LayoutState;

// Lays out a DOM document that has no render tree, from the computed style of its elements (the style layer of the
// cssstyle crate resolves it on demand) and the viewport the document was given (Style::setStandaloneViewport).
//
// The engine builds its layout boxes from renderers: the style composer builds the render tree from the DOM and computed
// style (RenderTreeUpdater, RenderTreeBuilder), and the layout integration builds layout boxes from the renderers
// (Layout::TreeBuilder, LayoutIntegration::BoxTreeUpdater), then lays out through RenderBlockFlow and LineLayout
// (RenderTreeDocumentLayout). This builds the layout box tree straight from the DOM, following the render tree's rules for
// the boxes it supports (which elements and text make boxes, anonymous block boxes around inline content next to blocks),
// and lays it out with the layout core's own formatting contexts from the initial containing block.
//
// The result describes the document as it was when laid out; after the document or its style changes, lay it out again.
//
// Supported: block containers (block, flow-root, list-item without its marker), inline boxes, inline-blocks, line breaks,
// text, floats, relative, absolute and fixed positioning, tables without captions (with the anonymous table boxes of
// CSS 2 17.2.1), canvases, iframes, images with both sizes given, display: none and display: contents. Anything else
// (flex, grid, multi-column, ruby, table captions and inline tables, other replaced elements and form controls, sticky
// positioning, shadow trees, generated content, blocks inside inline boxes) makes layout() fail with Status::Unsupported
// and the element that needs it, rather than lay it out wrongly.
class RendererFreeDocumentLayout final : public DocumentGeometry {
    WTF_MAKE_TZONE_ALLOCATED(RendererFreeDocumentLayout);
public:
    enum class Status : uint8_t {
        Ok,
        // The document has no viewport (see Style::setStandaloneViewport) and no host: there is no initial containing block.
        NoViewport,
        // The document needs a box this layout does not build yet; `detail` names the element and why.
        Unsupported,
    };

    static std::unique_ptr<RendererFreeDocumentLayout> layout(Document&, Status&, String& detail);
    ~RendererFreeDocumentLayout() final;

    LayoutSize viewportSize() const { return m_viewportSize; }

    std::optional<BoxGeometry> boxGeometry(const Node&) const final;
    Vector<Fragment> fragments(const Node&) const final;
    Vector<FloatRect> lineBoxes(const Node&) const final;
    Vector<FloatRect> clientRects(const Node&) const final;
    std::optional<ElementMetrics> elementMetrics(const Node&) const final;

private:
    RendererFreeDocumentLayout(Document&, LayoutSize viewportSize);

    String whyLayoutIsIncomplete() const;
    LayoutPoint absoluteBorderBoxTopLeft(const Box&) const;
    const ElementBox* inlineFormattingContextRoot(const Box&) const;
    std::optional<LayoutRect> absoluteBorderBox(const Box&) const;
    RefPtr<Element> offsetParent(const Element&) const;
    void addScrollableOverflow(const ElementBox& container, const ElementBox& scrollContainer, LayoutRect& area) const;

    Ref<Document> m_document;
    LayoutSize m_viewportSize;
    std::unique_ptr<InitialContainingBlock> m_initialContainingBlock;
    std::unique_ptr<LayoutState> m_layoutState;
    HashMap<const Node*, CheckedPtr<const Box>> m_boxForNode;
    // The nodes of m_boxForNode, kept alive so that a key never names a different node later.
    Vector<Ref<Node>> m_nodes;
};

} // namespace Layout
} // namespace WebCore
