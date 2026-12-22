// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include "RenderStageServices.h"
#include <optional>
#include <wtf/FastMalloc.h>
namespace WebCore {
class FrameViewLayoutClient;
class FrameViewPaintClient;
class FrameViewStyleClient;
// Cached typed handles of one view (G5 V). No ownership: the handles revoke on
// service detach and are rebound once from the document's current services.
// Light on purpose: LocalFrameViewBase.h includes it; bind() is defined with
// the typed clients in LocalFrameViewBase.cpp.
struct FrameViewStageState {
    WTF_DEPRECATED_MAKE_STRUCT_FAST_ALLOCATED(FrameViewStageState);
    std::optional<RenderStageFamilyHandle<FrameViewLayoutClient>> layout;
    std::optional<RenderStageFamilyHandle<FrameViewPaintClient>> paint;
    std::optional<RenderStageFamilyHandle<FrameViewStyleClient>> style;
    void bind(RenderStageServices&);
};
} // namespace WebCore
