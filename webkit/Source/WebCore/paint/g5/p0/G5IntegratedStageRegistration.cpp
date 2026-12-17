// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "GlyphDisplayListCacheRemoval.h"
#include "LayoutAttachment.h"
#include "RenderBox.h"
#include "RenderElement.h"
#include "RenderLayoutClient.h"
#include "RenderPaintClient.h"
#include "RenderStageServices.h"
#include <wtf/RefCounted.h>

namespace WebCore {
// Transitional upper adapters. Family packages replace their callers with exact
// family operations. These never enter either native manifest (removed at Z).
class IntegratedLegacyLayout final : public RenderLayoutClient, public RefCounted<IntegratedLegacyLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void layout(RenderElement& renderer) final { renderer.layout(); }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBox& renderer) const final { return renderer.computeIntrinsicLogicalWidths(); }
    RefPtr<LayoutAttachment> createAttachment(RenderObject&) final { return nullptr; }
    void willDetachRenderer(RenderObject&) final { }
};
class IntegratedLegacyPaint final : public RenderPaintClient, public RefCounted<IntegratedLegacyPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void paint(RenderElement& renderer, PaintInfo& info, const LayoutPoint& offset) final { renderer.paint(info, offset); }
    void willDetachRenderer(RenderObject&) final { }
};
static void installIntegratedLegacyStages(RenderStageServices& services, Document&)
{
    RELEASE_ASSERT(services.installLayout(adoptRef(*new IntegratedLegacyLayout)) == RenderStageStatus::Ok);
    RELEASE_ASSERT(services.installPaint(adoptRef(*new IntegratedLegacyPaint)) == RenderStageStatus::Ok);
}
// Directly compiled into each tool, never hidden in WebCore's thin archive.
// This registers only an immutable factory; all mutable clients are per-tree.
// It also connects layout's display boxes to the paint side's glyph display-list cache (a process-wide cache) before
// anything paints, since layout does not call paint itself.
[[maybe_unused]] static const bool registered = [] {
    registerIntegratedRenderStageInstaller(installIntegratedLegacyStages);
    installGlyphDisplayListCacheRemovalForInlineDisplayBoxes();
    return true;
}();
} // namespace WebCore
