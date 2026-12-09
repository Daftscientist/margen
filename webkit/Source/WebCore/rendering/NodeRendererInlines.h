// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/Node.h>
#include <WebCore/RenderBox.h>
#include <WebCore/RenderBoxModelObject.h>
#include <WebCore/RenderObject.h>
#include <WebCore/RendererHandle.h>

namespace WebCore {

// G3 D3/D10 (the G1 D10 technique): the render layer's inline half of Node's renderer accessors. Render, style,
// layout and page-runtime TUs include this header; dom and html TUs never do (they use RendererHandle).
//
// RenderObject derives from RendererHandle (RenderObjectHandle is its first base, rendering/RenderObject.h), so
// Node::m_renderer holds a RendererHandle* with no size or layout change. Node::renderer() and ContainerNode::renderer()
// convert back without a complete type (dom/Node.h, dom/ContainerNodeInlines.h); the two accessors that need the complete
// types of the render tree are defined here (G3 Z, design D15 closed):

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


inline void Node::setRenderer(RenderObject* renderer)
{
    m_renderer = toHandle(renderer);
    // Node::renderer() converts back without the complete type (dom/Node.h).
    ASSERT(!renderer || reinterpret_cast<RenderObject*>(m_renderer) == renderer);
}

inline RenderBox* Node::renderBox() const
{
    return dynamicDowncast<RenderBox>(renderer());
}

inline RenderBoxModelObject* Node::renderBoxModelObject() const
{
    return dynamicDowncast<RenderBoxModelObject>(renderer());
}

} // namespace WebCore
