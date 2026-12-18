// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <wtf/AbstractRefCounted.h>
namespace WebCore {
class GradientRendererCache : public AbstractRefCounted {
public:
    virtual ~GradientRendererCache() = default;
};
}
