// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/BoundaryPoint.h>
#include <WebCore/LayoutRect.h>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

class DOMRect;
class DOMRectList;
class Element;
class FloatRect;
class IntRect;
class Node;
class Range;
class TreeScope;

enum class HitTestSource : bool;

// G3 D9: geometry, hit testing and scrolling that dom/html read from the render tree today. Each operation
// is the body the DOM member runs after its updateLayout*() call (which stays in the DOM member), moved, not
// rewritten (IR implements it over the render tree; N1, N2, D2, H1-H3 switch the callers). Signatures are
// the DOM members' with the receiver as first argument. With no render layer there is no geometry: zero
// sizes, empty rects, no hit.
class DocumentLayoutQueries {
public:
    // Element (CSSOM View).
    virtual int offsetLeft(Element&) = 0;
    virtual int offsetTop(Element&) = 0;
    virtual int offsetWidth(Element&) = 0;
    virtual int offsetHeight(Element&) = 0;
    virtual Element* offsetParent(Element&) = 0;
    virtual int clientLeft(Element&) = 0;
    virtual int clientTop(Element&) = 0;
    virtual int clientWidth(Element&) = 0;
    virtual int clientHeight(Element&) = 0;
    virtual int scrollLeft(Element&) = 0;
    virtual int scrollTop(Element&) = 0;
    virtual void setScrollLeft(Element&, int) = 0;
    virtual void setScrollTop(Element&, int) = 0;
    virtual int scrollWidth(Element&) = 0;
    virtual int scrollHeight(Element&) = 0;
    virtual double currentCSSZoom(Element&) = 0;
    virtual FloatRect boundingClientRect(Element&) = 0;
    virtual Ref<DOMRectList> clientRects(Element&) = 0;
    virtual IntRect boundingBoxInRootViewCoordinates(const Element&) const = 0;
    // Element::absoluteEventBounds's body. Output contract: every implementation first sets both flags to
    // false, as that body does, so callers may pass uninitialized bools; the null one then returns an empty rect
    // (today's no-renderer path).
    virtual LayoutRect absoluteEventBounds(Element&, bool& boundsIncludeAllDescendantElements, bool& includesFixedPositionElements) = 0;

    // TreeScope / Document hit testing.
    virtual RefPtr<Node> nodeFromPoint(TreeScope&, const LayoutPoint& clientPoint, LayoutPoint* localPoint, HitTestSource) = 0;
    virtual Vector<Ref<Element>> elementsFromPoint(TreeScope&, double clientX, double clientY, HitTestSource) = 0;
    virtual std::optional<BoundaryPoint> caretPositionFromPoint(Document&, const LayoutPoint& clientPoint, HitTestSource) = 0;

    // Range.
    virtual Ref<DOMRectList> clientRects(const Range&) = 0;
    virtual Ref<DOMRect> boundingClientRect(const Range&) = 0;

protected:
    ~DocumentLayoutQueries() = default;
};

} // namespace WebCore
