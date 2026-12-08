/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2005 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2005-2026 Samuel Weinig (sam@webkit.org)
 * Copyright (C) 2005-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2010-2018 Google Inc. All rights reserved.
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


// G5 A2 (compose stage adapter): the style-facing half of RenderElement.
//
// Direct style resolution and the anchor scroll snapshots belong to the compose stage (G4).
// RenderElement asks for them through RenderElementStyleClient instead of reaching
// Style::Resolver or G4AnchorScrollSnapshots itself.

#include "config.h"
#include <WebCore/RenderElementStageClients.h>

#include "Element.h"
#include <WebCore/G4AnchorScrollSnapshots.h>
#include "RenderBox.h"
#include "ResolvedStyle.h"
#include "StyleResolver.h"
#include <wtf/RefCounted.h>

namespace WebCore {

static RenderElementStyleCounters& styleCounters()
{
    static RenderElementStyleCounters counters;
    return counters;
}
RenderElementStyleCounters renderElementStyleCounters() { return styleCounters(); }

class IntegratedRenderElementStyle final : public RenderElementStyleClient, public RefCounted<IntegratedRenderElementStyle> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* element = dynamicDowncast<RenderElement>(renderer); element && element->m_elementStageState)
            element->m_elementStageState->style.reset();
    }
    std::unique_ptr<Style::ComputedStyle> resolvePseudoElementStyle(Element& element, const Style::PseudoElementRequest& pseudoElementRequest, const Style::ComputedStyle& parentStyle) final
    {
        ++styleCounters().pseudoStyleResolutions;
        Ref styleResolver = element.styleResolver();
        auto resolvedStyle = styleResolver->styleForPseudoElement(element, pseudoElementRequest, { &parentStyle });
        if (!resolvedStyle)
            return nullptr;
        return WTF::move(resolvedStyle->style);
    }
    void captureAnchorScrollSnapshots(RenderBox& anchored) final
    {
        ++styleCounters().anchorSnapshots;
        G4AnchorScrollSnapshots::captureScrollSnapshots(anchored);
    }
};

void installRenderElementStyleFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderElementStyleClient>(adoptRef(*new IntegratedRenderElementStyle)) == RenderStageStatus::Ok);
}

} // namespace WebCore
