/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2024 Apple Inc. All rights reserved.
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
 */

// G5 V (compose stage): the one view operation that needs a Styleable, which only the compose stage can
// build from a renderer. RenderView::unregisterPositionTryBox() reaches it through FrameViewStyleClient.

#include "config.h"
#include <WebCore/FrameViewStageClients.h>

#include "Document.h"
#include "LocalFrameViewBase.h"
#include "RenderObjectDocument.h"
#include "RenderView.h"
#include "StyleDocumentScope.h"
#include "StyleableRenderAdapter.h"
#include <wtf/RefCounted.h>

namespace WebCore {

static FrameViewStyleCounters& styleCounters()
{
    static FrameViewStyleCounters counters;
    return counters;
}
FrameViewStyleCounters frameViewStyleCounters() { return styleCounters(); }

void RenderView::forgetLastSuccessfulPositionOptionImplementation(const RenderBox& box)
{
    if (auto styleable = RenderingIntegration::StyleableRenderAdapter::fromRenderer(box))
        Style::documentScope(document()).forgetLastSuccessfulPositionOptionIndex(*styleable);
}

class IntegratedFrameViewStyle final : public FrameViewStyleClient, public RefCounted<IntegratedFrameViewStyle> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void forgetLastSuccessfulPositionOption(RenderView& view, const RenderBox& box) final
    {
        ++styleCounters().positionOptionResets;
        view.forgetLastSuccessfulPositionOptionImplementation(box);
    }
    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* view = dynamicDowncast<RenderView>(renderer))
            view->frameView().releaseStageHandles();
    }
};

void installFrameViewStyleFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<FrameViewStyleClient>(adoptRef(*new IntegratedFrameViewStyle)) == RenderStageStatus::Ok);
}

} // namespace WebCore
