// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "IntSize.h"
#include "StyleInvalidationClient.h"
#include "StyleRenderFactsProvider.h"
#include <tuple>

namespace WebCore::Style {

using StyleMediaQueryViewportState = std::tuple<IntSize, float, bool>;

// G3 style-extension bridge for scope invalidation. The factory is registered
// explicitly by compose. A session borrows one coherent render generation and
// retains all identities until its destruction; no operation forces layout.
// Renderer-free callers may provide their own implementation.
class StyleScopeInvalidationServices : public StyleDependencyFactsProvider, public StyleInvalidationClient {
public:
    virtual bool hasRenderView() const = 0;
    virtual StyleMediaQueryViewportState mediaQueryViewportState() const = 0;
    // The applied box style only, never computedStyle() (which may resolve style).
    // Missing box returns nullptr, including display:contents.
    virtual const ComputedStyle* existingStyle(const Element&) const = 0;
    // Preserve the animation notification's side effects even with no box style.
    virtual bool viewportSizeDidChange(Element&) = 0;
    virtual void updateAnchorScrollAdjustments() = 0;
};

} // namespace WebCore::Style
