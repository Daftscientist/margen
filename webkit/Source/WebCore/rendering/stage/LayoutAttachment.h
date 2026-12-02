// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <cstdint>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
namespace WebCore {
class RenderObject;
// Implemented in boxlayout. No concrete layout object is exposed to rendertree.
class LayoutAttachment : public AbstractRefCountedAndCanMakeWeakPtr<LayoutAttachment> {
public:
    virtual ~LayoutAttachment() = default;
    // Called exactly once, while renderer is alive, after free lookup removal.
    virtual void willDetach(RenderObject&) = 0;
    virtual uint64_t publishedGeometryVersion() const = 0;
    virtual bool needsLayout() const = 0;
};
} // namespace WebCore
