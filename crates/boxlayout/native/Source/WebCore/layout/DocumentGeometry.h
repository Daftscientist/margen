// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/FloatRect.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/LayoutUnit.h>
#include <optional>
#include <wtf/Noncopyable.h>
#include <wtf/RefPtr.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/Vector.h>

namespace WebCore {

class Element;
class Node;

namespace Layout {

// Where a layout put the content of a document. There are two layouts: RendererFreeDocumentLayout, of a document alone, and
// RenderTreeDocumentLayout, of a document's render tree. Both answer the same questions in the same units.
class DocumentGeometry {
    WTF_MAKE_NONCOPYABLE(DocumentGeometry);
public:
    virtual ~DocumentGeometry() = default;

    // The geometry of the box an element generates, in the coordinates of the initial containing block (CSS pixels from
    // the top left of the viewport). Inline boxes report their first fragment's box; see fragments() for all of them.
    struct BoxGeometry {
        LayoutRect borderBox;
        LayoutUnit marginTop, marginRight, marginBottom, marginLeft;
        LayoutUnit borderTop, borderRight, borderBottom, borderLeft;
        LayoutUnit paddingTop, paddingRight, paddingBottom, paddingLeft;
    };
    virtual std::optional<BoxGeometry> boxGeometry(const Node&) const = 0;

    // The pieces of a text node (one per line, and per bidi run), or of an inline box, as the lines placed them. For text,
    // `start` and `end` are the offsets of the piece's characters in the node's data.
    struct Fragment {
        FloatRect rect;
        unsigned start { 0 };
        unsigned end { 0 };
        size_t lineIndex { 0 };
    };
    virtual Vector<Fragment> fragments(const Node&) const = 0;

    // The line boxes of an element whose box lays out inline content (a block container with inline children), in
    // initial containing block coordinates. Empty for any other element.
    virtual Vector<FloatRect> lineBoxes(const Node&) const = 0;

    // CSSOM View (https://drafts.csswg.org/cssom-view/#extension-to-the-element-interface): the geometry an element
    // reports to script. Nothing is scrolled, so viewport coordinates are initial containing block coordinates and scroll
    // positions are 0. Transforms count only in the layout of a render tree.

    // getClientRects(): the border box of each piece of the element's box (one per line for an inline box, otherwise one).
    // Empty when the element makes no box.
    virtual Vector<FloatRect> clientRects(const Node&) const = 0;

    // The rest, as Element computes them from the render tree, rounded as it rounds them.
    struct ElementMetrics {
        // getBoundingClientRect(): the smallest rectangle around the client rects that have an area.
        FloatRect boundingClientRect;
        // offsetParent, and offsetLeft and offsetTop from its padding edge (with WebKit's exceptions for <body> and tables).
        RefPtr<Element> offsetParent;
        int offsetLeft { 0 };
        int offsetTop { 0 };
        int offsetWidth { 0 };
        int offsetHeight { 0 };
        // The widths of the left and top borders, and the size of the padding box (of the viewport for the root element,
        // or for <body> in quirks mode). 0 for an element without a box or with an inline box.
        int clientLeft { 0 };
        int clientTop { 0 };
        int clientWidth { 0 };
        int clientHeight { 0 };
        // The size of the scrollable area: the padding box and the border boxes and text of the descendants it contains,
        // from its top left corner (of the document for the root element, at least the viewport).
        int scrollWidth { 0 };
        int scrollHeight { 0 };
    };
    // Null for a node that is not an element.
    virtual std::optional<ElementMetrics> elementMetrics(const Node&) const = 0;

protected:
    DocumentGeometry() = default;
};

} // namespace Layout
} // namespace WebCore
