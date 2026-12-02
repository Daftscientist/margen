// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderStageServices.h"
#include <wtf/AbstractRefCounted.h>
namespace WebCore {
class RenderLayer;
class FloatRect;
class RenderCompositingAttachment : public AbstractRefCounted {
public:
    virtual ~RenderCompositingAttachment() = default;
    virtual void willDetach() = 0;
};
class RenderCompositingClient : public RenderStageClient {
public:
    virtual RefPtr<RenderCompositingAttachment> createAttachment(RenderLayer&) = 0;
    virtual bool paintsIntoWindow(const RenderLayer&) const = 0;
    virtual bool supports3DTransforms() const = 0;
    virtual void setNeedsCompositingUpdate(RenderLayer&) = 0;
    virtual void willDetachRenderer(RenderObject&) = 0;
};
} // namespace WebCore
