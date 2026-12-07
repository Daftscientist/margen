// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "ElementRendererUpdate.h"
#include <wtf/Forward.h>

namespace WebCore {

class IntRect;
class CachedImage;
struct RecentSearch;

namespace Style {
class ComputedStyle;
}

// G3 D3: the DOM-facing operations of a renderer. RenderObject derives from it first (IR), so
// Node::m_renderer can become RendererHandle* with no size or layout change. Geometry is not here; it is
// in DocumentLayoutQueries. The operations take no render-layer enums: they are the forms dom/html call
// today (RenderObject::repaint(ForceRepaint::No), setNeedsLayout(MarkingBehavior::MarkContainingBlockChain)).
// Because those RenderObject members have default arguments, IR implements this interface in a
// rendering-side adapter base rather than by redeclaring the members in RenderObject.
// P0b (IR): isSkippedContent(), style() and setNeedsLayoutAndInvalidateContentLogicalWidths() are named
// isContentSkipped(), computedStyle() and setNeedsLayoutAndInvalidateLogicalWidths() here: RenderObject has
// non-virtual members with exactly the P0 names and signatures, which would silently become virtual (and
// style() is the hottest accessor of the render tree) once RenderObject derives from this interface.
class RendererHandle {
public:
    virtual void repaint() const = 0;
    virtual void setNeedsLayout() = 0;
    virtual void setNeedsLayoutAndInvalidateLogicalWidths() = 0; // RenderObject::setNeedsLayoutAndInvalidateContentLogicalWidths()
    virtual void elementStateDidChange(ElementRendererUpdate) = 0; // RenderObject's default: nothing
    virtual bool isContentSkipped() const = 0; // RenderObject::isSkippedContent()
    virtual const Style::ComputedStyle& computedStyle() const = 0; // RenderObject::style()
    // P0b (N1): RenderElement::mayCauseRepaintInsideViewport(const IntRect* visibleRect) for Element::mayCauseRepaintInsideViewport
    // (named differently because RenderElement's member would otherwise override this operation).
    virtual bool mayRepaintInsideViewport(const IntRect* visibleRect = nullptr) const = 0;
    // P0b (H1): RenderObject::isRenderBox() (not virtual there: the name would collide), for the null tests of Node::renderBox() in the form controls.
    virtual bool isBoxRenderer() const = 0;
    // P0b (H1): RenderSearchField::updatePopup(name, searches) for SearchInputType; every other renderer ignores it.
    virtual void updateSearchPopup(const AtomString& name, const Vector<RecentSearch>&) = 0;
    // P0b (H1): is<RenderSearchField>(renderer), for the places that read a search field renderer's style or state.
    virtual bool isSearchFieldRenderer() const = 0;
    // P0b (H1): ImageInputType (the RenderImage of an <input type=image>): RenderImage::updateAltText(); and ImageInputType::attach's
    // RenderImageResource::setCachedImage(image) followed, with no image at all, by RenderImage::setImageSizeForAltText().
    // Renderers of other classes ignore both.
    virtual void imageInputAltTextDidChange() = 0;
    virtual void attachImageInputResource(CachedImage*) = 0;

protected:
    ~RendererHandle() = default; // renderers are destroyed by the render layer only
};

} // namespace WebCore
