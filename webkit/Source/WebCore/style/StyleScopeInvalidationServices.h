// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "IntSize.h"
#include "StyleInvalidationClient.h"
#include "StyleRenderFactsProvider.h"
#include <tuple>

namespace WebCore::Style {

using StyleMediaQueryViewportState = std::tuple<IntSize, float, bool>;

// G3 style-extension bridge for scope invalidation. Compose registers the integrated
// factory; absent registration uses lower no-render-tree services. Dependency passes
// may borrow explicit session services through DocumentScope overloads. A session
// retains identities for one render generation; no operation forces layout.
class StyleScopeInvalidationServices : public StyleDependencyFactsProvider, public StyleInvalidationClient {
public:
    virtual bool hasRenderView() const = 0;
    virtual StyleMediaQueryViewportState mediaQueryViewportState() const = 0;
    virtual void updateAnchorScrollAdjustments() = 0;
};

} // namespace WebCore::Style
