// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D3: outbound actions of style invalidation. Scope computes which elements and
// dependencies changed (P3); the compose adapter performs renderer mutations such as
// setNeedsLayout and render-view notifications. Distinct from G3's
// WebCore::StyleInvalidationClient (DOM mutation brackets): this is Style::.

#include "StyleRenderInputs.h"
#include <span>
#include <wtf/OptionSet.h>

namespace WebCore::Style {

// The initial containing block update (StyleResolutionResult.h); the client only passes it on.
struct StyleRootStyleChanges;

enum class StyleInvalidationReason : uint8_t {
    Style = 1 << 0,
    Layout = 1 << 1,
    Container = 1 << 2,
    Anchor = 1 << 3,
    Viewport = 1 << 4,
    Root = 1 << 5,
    Animation = 1 << 6,
    PositionTry = 1 << 7,
};

struct StyleInvalidation {
    StyleElementIdentity identity;
    OptionSet<StyleInvalidationReason> reasons;
};

class StyleInvalidationClient {
public:
    virtual ~StyleInvalidationClient() = default;
    virtual void applyInvalidations(std::span<const StyleInvalidation>) = 0;
    virtual void requestStylePass(OptionSet<StyleInvalidationReason>) = 0;
    virtual void publishRootStyleChanges(const StyleRootStyleChanges&) = 0;
    // Author style sheets changed: the box tree style of the initial containing block caches a font cascade built for the
    // previous font selector; refresh it with the document's selector (a no-op without a render view).
    virtual void updateRenderViewFontCascade() = 0;
};

// Absence semantics: with no render tree every renderer-side action of today's code
// is skipped by its renderer null check, while the DOM-side style invalidation that
// Scope performs itself still happens. Never install for a living render tree.
class DetachedStyleInvalidationClient final : public StyleInvalidationClient {
public:
    void applyInvalidations(std::span<const StyleInvalidation>) final { }
    void requestStylePass(OptionSet<StyleInvalidationReason>) final { }
    void publishRootStyleChanges(const StyleRootStyleChanges&) final { }
    void updateRenderViewFontCascade() final { }
};

} // namespace WebCore::Style
