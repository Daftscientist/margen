// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "ElementRendererUpdate.h"
#include <wtf/Forward.h>
#include <cstdint>

namespace WebCore {

class CachedImage;
class HTMLAreaElement;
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
    // CheckedPtr's inline protocol delegates to separate virtual hooks. Keep these names
    // non-virtual: RenderObject's deletion checks must keep reading its counter directly,
    // including after destruction; some renderer subclasses also implement client interfaces.
    void incrementCheckedPtrCount() const { incrementRendererCheckedPtrCount(); }
    void decrementCheckedPtrCount() const { decrementRendererCheckedPtrCount(); }
    uint32_t checkedPtrCountWithoutThreadCheck() const { return rendererCheckedPtrCountWithoutThreadCheck(); }

    virtual void incrementRendererCheckedPtrCount() const = 0;
    virtual void decrementRendererCheckedPtrCount() const = 0;
    virtual uint32_t rendererCheckedPtrCountWithoutThreadCheck() const = 0;

    virtual void repaint() const = 0;
    virtual void setNeedsLayout() = 0;
    virtual void setNeedsLayoutAndInvalidateLogicalWidths() = 0; // RenderObject::setNeedsLayoutAndInvalidateContentLogicalWidths()
    virtual void elementStateDidChange(ElementRendererUpdate) = 0; // RenderObject's default: nothing
    virtual bool isContentSkipped() const = 0; // RenderObject::isSkippedContent()
    virtual const Style::ComputedStyle& computedStyle() const = 0; // RenderObject::style()
    // P0b (N1): RenderElement::mayCauseRepaintInsideViewport(const IntRect* visibleRect) for Element::mayCauseRepaintInsideViewport
    // (named differently because RenderElement's member would otherwise override this operation).
    virtual bool mayRepaintInsideViewport(const IntRect* visibleRect = nullptr) const = 0;
    // P0b (H3): the image, image-map and table-column notifications that carry an argument or a result (P0 deviation 5
    // left them to their packages). Each is the RenderImage or RenderTableCol member of the same name in the comment;
    // renderers of other classes ignore them (false for the two queries), as the dynamicDowncast guards they replace did.
    virtual bool isImageRenderer() const = 0; // is<RenderImage>(renderer)
    // HTMLImageElement::didAttachRenderers: gives a RenderImage's image resource the loader's image unless it has one
    // (false: not a RenderImage, or the resource already has an image), and with no image at all sizes the renderer for
    // its alt text (RenderImageResource::setCachedImage, RenderImage::setImageSizeForAltText).
    virtual bool attachImageResource(CachedImage*) = 0;
    virtual void imageDevicePixelRatioDidChange(float) = 0; // RenderImage::setImageDevicePixelRatio
    virtual void areaElementFocusDidChange(HTMLAreaElement*) = 0; // RenderImage::areaElementFocusChanged
    // HTMLTableColElement's width attribute: relayout when the box does not already have the width (RenderTableCol).
    virtual void tableColumnWidthAttributeDidChange(int newWidth) = 0;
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
