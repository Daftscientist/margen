/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"
#include "RenderDeprecatedFlexibleBox.h"

#include "ContentWidthMeasurement.h"
#include "RenderBoxInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <WebCore/RenderDeprecatedFlexibleBoxStageClients.h>
#include <WebCore/RenderDeprecatedFlexibleBoxStageState.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderDeprecatedFlexibleBox);

RenderDeprecatedFlexibleBox::RenderDeprecatedFlexibleBox(Element& element, Style::ComputedStyle&& style)
    : RenderBlock(RenderObject::Type::DeprecatedFlexibleBox, element, WTF::move(style), { })
{
    setChildrenInline(false); // All of our children must be block-level
    m_stretchingChildren = false;
}

RenderDeprecatedFlexibleBox::~RenderDeprecatedFlexibleBox() = default;

RenderDeprecatedFlexibleBoxStageBundle::RenderDeprecatedFlexibleBoxStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<RenderDeprecatedFlexibleBoxLayoutClient>())
{
}

// The typed client is shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
// Executing a family operation without its service stops explicitly: a required layout operation is
// never replaced by a silent default.
static RenderDeprecatedFlexibleBoxStageBundle& renderDeprecatedFlexibleBoxStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<RenderDeprecatedFlexibleBoxStageBundle>>> bundles;
    static RenderDeprecatedFlexibleBoxStageBundle* last = nullptr;
    if (last && last->context.get() == &services)
        return *last;
    last = nullptr;
    bundles->removeAllMatching([](auto& bundle) { return !bundle->context; });
    for (auto& bundle : bundles.get()) {
        if (bundle->context.get() == &services) {
            last = bundle.get();
            return *last;
        }
    }
    bundles->append(makeUnique<RenderDeprecatedFlexibleBoxStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

static RenderDeprecatedFlexibleBoxLayoutClient* renderDeprecatedFlexibleBoxLayoutClientIfAvailable(const RenderDeprecatedFlexibleBox& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? renderDeprecatedFlexibleBoxStageBundle(*services).layout.get() : nullptr;
}

static RenderDeprecatedFlexibleBoxLayoutClient& renderDeprecatedFlexibleBoxLayoutClient(const RenderDeprecatedFlexibleBox& renderer)
{
    auto* client = renderDeprecatedFlexibleBoxLayoutClientIfAvailable(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderDeprecatedFlexibleBox layout capability is unavailable");
    return *client;
}

// Forwarding members: the original signatures stay here (vtable slots, and clearLineClamp for the style
// change below); the bodies are RenderDeprecatedFlexibleBox::<name>Implementation in
// layout/algorithms/g5/f/RenderDeprecatedFlexibleBoxLayout.cpp.

void RenderDeprecatedFlexibleBox::layoutBlock(RelayoutChildren relayoutChildren, LayoutUnit pageHeight)
{
    renderDeprecatedFlexibleBoxLayoutClient(*this).layoutBlock(*this, relayoutChildren, pageHeight);
}

std::pair<LayoutUnit, LayoutUnit> RenderDeprecatedFlexibleBox::computeIntrinsicLogicalWidths() const
{
    ContentWidthMeasurement measurement { *this };
    return renderDeprecatedFlexibleBoxLayoutClient(*this).computeIntrinsicLogicalWidths(*this);
}

void RenderDeprecatedFlexibleBox::computeIntrinsicLogicalWidthContributions()
{
    renderDeprecatedFlexibleBoxLayoutClient(*this).computeIntrinsicLogicalWidthContributions(*this);
}

// Clearing a line clamp undoes what a layout did: it drops the sizes the clamp gave the children and marks
// them, and their out-of-flow boxes, for layout. A style change runs it, and styles are applied to trees
// that have no layout engine. In a context that never had a layout service no child was ever sized by a
// line clamp and no out-of-flow list exists, so there is nothing to clear. A context whose layout service
// was detached while the tree lives may still hold such sizes and nothing is left that can clear them:
// that is a lifetime violation (a layout service must outlive the renderers it laid out), and it stops
// instead of leaving stale sizes behind.
void RenderDeprecatedFlexibleBox::clearLineClamp()
{
    if (auto* client = renderDeprecatedFlexibleBoxLayoutClientIfAvailable(*this))
        return client->clearLineClamp(*this);
    auto* services = renderStageServices(*this);
    RELEASE_ASSERT_WITH_MESSAGE(!services || !services->wasDetached(RenderStageKind::Layout), "RenderDeprecatedFlexibleBox line clamp needs the layout service that was detached");
}

void RenderDeprecatedFlexibleBox::styleWillChange(Style::Difference diff, const Style::ComputedStyle& newStyle)
{
    auto shouldClearLineClamp = [&] {
        auto* oldStyle = hasInitializedStyle() ? &style() : nullptr;
        if (!oldStyle || oldStyle->lineClamp().isNone())
            return false;
        if (newStyle.lineClamp().isNone())
            return true;
        return newStyle.boxOrient() == BoxOrient::Horizontal;
    };
    if (shouldClearLineClamp())
        clearLineClamp();
    RenderBlock::styleWillChange(diff, newStyle);
}

ASCIILiteral RenderDeprecatedFlexibleBox::renderName() const
{
    if (isFloating())
        return "RenderDeprecatedFlexibleBox (floating)"_s;
    if (isOutOfFlowPositioned())
        return "RenderDeprecatedFlexibleBox (positioned)"_s;
    // FIXME: Temporary hack while the new generated content system is being implemented.
    if (isPseudoElement())
        return "RenderDeprecatedFlexibleBox (generated)"_s;
    if (isAnonymous())
        return "RenderDeprecatedFlexibleBox (generated)"_s;
    if (isRelativelyPositioned())
        return "RenderDeprecatedFlexibleBox (relative positioned)"_s;
    return "RenderDeprecatedFlexibleBox"_s;
}

} // namespace WebCore
