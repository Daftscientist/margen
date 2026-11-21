/*
 * Copyright (C) 2026 Margen contributors
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 */

#include "config.h"

#include "GraphicsLayer.h"
#include "GraphicsLayerFactory.h"

namespace WebCore {

// Margen core profile: a software (no-op) GraphicsLayer. Margen never composites (accelerated compositing is
// disabled), so the full profile's TextureMapper / coordinated-graphics backends are dropped from the core
// build and replaced by this stub. The two pure virtuals are no-ops; nothing in core ever paints a
// compositing layer, so these layers exist only to satisfy the compositing entry points.
class SoftwareGraphicsLayer final : public GraphicsLayer {
public:
    SoftwareGraphicsLayer(Type type, GraphicsLayerClient& client)
        : GraphicsLayer(type, client)
    {
    }

private:
    void setNeedsDisplay() final { }
    void setNeedsDisplayInRect(const FloatRect&, ShouldClipToLayer) final { }
};

bool GraphicsLayer::supportsLayerType(Type type)
{
    switch (type) {
    case Type::Normal:
    case Type::Structural:
    case Type::PageTiledBacking:
    case Type::ScrollContainer:
    case Type::ScrolledContents:
    case Type::TiledBacking:
    case Type::Shape:
        return true;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

Ref<GraphicsLayer> GraphicsLayer::create(GraphicsLayerFactory* factory, GraphicsLayerClient& client, Type layerType)
{
    if (factory)
        return factory->createGraphicsLayer(layerType, client);

    return adoptRef(*new SoftwareGraphicsLayer(layerType, client));
}

} // namespace WebCore
