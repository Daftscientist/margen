// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/FloatRect.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/LayoutSize.h>
#include <wtf/CheckedPtr.h>
#include <wtf/HashMap.h>
#include <wtf/Ref.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/Vector.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class Document;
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
// (Layout::TreeBuilder, LayoutIntegration::BoxTreeUpdater), then lays out through RenderBlockFlow and LineLayout. Neither the
// render tree nor the composer is in a crate yet, so this builds the layout box tree straight from the DOM, following the
// render tree's rules for the boxes it supports (which elements and text make boxes, anonymous block boxes around inline
// content next to blocks), and lays it out with the layout core's own formatting contexts from the initial containing
// block. When the render tree and the style composer are crates, they replace the tree building here and their layout
// replaces this driver for documents with a render tree.
//
// The result describes the document as it was when laid out; after the document or its style changes, lay it out again.
//
// Supported: block containers (block, flow-root, list-item without its marker), inline boxes, inline-blocks, line breaks,
// text, floats, relatively positioned boxes, display: none and display: contents. Anything else (tables, flex, grid,
// ruby, replaced elements and form controls, shadow trees, generated content, blocks inside inline boxes) makes layout()
// fail with Status::Unsupported and the element that needs it, rather than lay it out wrongly.
class RendererFreeDocumentLayout {
    WTF_MAKE_TZONE_ALLOCATED(RendererFreeDocumentLayout);
    WTF_MAKE_NONCOPYABLE(RendererFreeDocumentLayout);
public:
    enum class Status : uint8_t {
        Ok,
        // The document has no viewport (see Style::setStandaloneViewport) and no host: there is no initial containing block.
        NoViewport,
        // The document needs a box this layout does not build yet; `detail` names the element and why.
        Unsupported,
    };

    static std::unique_ptr<RendererFreeDocumentLayout> layout(Document&, Status&, String& detail);
    ~RendererFreeDocumentLayout();

    LayoutSize viewportSize() const { return m_viewportSize; }

    // The geometry of the box an element generates, in the coordinates of the initial containing block (CSS pixels from
    // the top left of the viewport). Inline boxes report their first fragment's box; see fragments() for all of them.
    struct BoxGeometry {
        LayoutRect borderBox;
        LayoutUnit marginTop, marginRight, marginBottom, marginLeft;
        LayoutUnit borderTop, borderRight, borderBottom, borderLeft;
        LayoutUnit paddingTop, paddingRight, paddingBottom, paddingLeft;
    };
    std::optional<BoxGeometry> boxGeometry(const Node&) const;

    // The pieces of a text node (one per line, and per bidi run), or of an inline box, as the lines placed them. For text,
    // `start` and `end` are the offsets of the piece's characters in the node's data.
    struct Fragment {
        FloatRect rect;
        unsigned start { 0 };
        unsigned end { 0 };
        size_t lineIndex { 0 };
    };
    Vector<Fragment> fragments(const Node&) const;

    // The line boxes of an element whose box lays out inline content (a block container with inline children), in
    // initial containing block coordinates. Empty for any other element.
    Vector<FloatRect> lineBoxes(const Node&) const;

private:
    RendererFreeDocumentLayout(Document&, LayoutSize viewportSize);

    LayoutPoint absoluteBorderBoxTopLeft(const Box&) const;
    const ElementBox* inlineFormattingContextRoot(const Box&) const;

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
