// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <wtf/AbstractRefCounted.h>
#include <wtf/Forward.h>
namespace WebCore {
class FloatPoint;
class GraphicsContext;
// Concrete runs use thread-safe ref counts; releasing a handle crosses only this vtable.
class PreparedGlyphRun : public AbstractRefCounted {
public:
    virtual ~PreparedGlyphRun() = default;
    virtual void replay(GraphicsContext&, const FloatPoint&) const = 0;
    virtual void dump(WTF::TextStream&) const = 0;
};
}
