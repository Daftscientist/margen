// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "ElementRendererUpdate.h"

namespace WebCore {

namespace Style {
class ComputedStyle;
}

// G3 D3: the DOM-facing operations of a renderer. RenderObject derives from it first (IR), so
// Node::m_renderer can become RendererHandle* with no size or layout change. Geometry is not here; it is
// in DocumentLayoutQueries. The operations take no render-layer enums: they are the forms dom/html call
// today (RenderObject::repaint(ForceRepaint::No), setNeedsLayout(MarkingBehavior::MarkContainingBlockChain)).
// Because those RenderObject members have default arguments, IR implements this interface in a
// rendering-side adapter base rather than by redeclaring the members in RenderObject.
class RendererHandle {
public:
    virtual void repaint() const = 0;
    virtual void setNeedsLayout() = 0;
    virtual void setNeedsLayoutAndInvalidateContentLogicalWidths() = 0;
    virtual void elementStateDidChange(ElementRendererUpdate) = 0; // RenderObject's default: nothing
    virtual bool isSkippedContent() const = 0;
    virtual const Style::ComputedStyle& style() const = 0;

protected:
    ~RendererHandle() = default; // renderers are destroyed by the render layer only
};

} // namespace WebCore
