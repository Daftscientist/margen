// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/RenderObject.h>
#include <WebCore/RendererHandle.h>

namespace WebCore {

// G3 D3/D10 (the G1 D10 technique): the render layer's inline half of Node's renderer accessors. Render, style,
// layout and page-runtime TUs include this header; dom and html TUs never do (they use RendererHandle).
//
// RenderObject derives from RendererHandle (RenderObjectHandle is its first base, rendering/RenderObject.h), so
// Node::m_renderer can hold a RendererHandle* with no size or layout change, and these two conversions are all
// that Node::renderer(), Node::renderBox(), Node::renderBoxModelObject() and Document::renderView() need:
//
//     inline RenderObject* Node::renderer() const { return toRenderer(m_renderer); }
//     inline RenderBox* Node::renderBox() const { return dynamicDowncast<RenderBox>(renderer()); }
//     inline RenderBoxModelObject* Node::renderBoxModelObject() const { return dynamicDowncast<RenderBoxModelObject>(renderer()); }
//
// N2 (Node.h, NodeInlines.h) and D1 (Document.h) move the four definitions here when they change m_renderer and
// the render view to the handle and the render extension. Until then the definitions stay in dom, because a
// definition that needs the complete RenderObject cannot leave Node.h while dom and html TUs still call
// renderer() without including a render header (design D15).

inline RenderObject* toRenderer(RendererHandle* handle)
{
    return handle ? &static_cast<RenderObject&>(static_cast<RenderObjectHandle&>(*handle)) : nullptr;
}

inline const RenderObject* toRenderer(const RendererHandle* handle)
{
    return handle ? &static_cast<const RenderObject&>(static_cast<const RenderObjectHandle&>(*handle)) : nullptr;
}

inline RenderObject& toRenderer(RendererHandle& handle)
{
    return static_cast<RenderObject&>(static_cast<RenderObjectHandle&>(handle));
}

inline const RenderObject& toRenderer(const RendererHandle& handle)
{
    return static_cast<const RenderObject&>(static_cast<const RenderObjectHandle&>(handle));
}

inline RendererHandle* toHandle(RenderObject* renderer) { return renderer; }
inline const RendererHandle* toHandle(const RenderObject* renderer) { return renderer; }

} // namespace WebCore
