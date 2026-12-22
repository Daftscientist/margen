/*
 * Copyright (C) 2009 Nokia Corporation and/or its subsidiary(-ies).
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

#pragma once

#include "RenderBlockFlow.h"

namespace WebCore {

class HTMLElement;
class HTMLMeterElement;

class RenderMeter final : public RenderBlockFlow {
    WTF_MAKE_TZONE_ALLOCATED(RenderMeter);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(RenderMeter);
public:
    RenderMeter(HTMLElement&, Style::ComputedStyle&&);
    virtual ~RenderMeter();

    HTMLMeterElement* NODELETE meterElement() const;
    void updateFromElement() override;

private:
    void updateLogicalWidth() override;
    LogicalExtentComputedValues computeLogicalHeight(LayoutUnit logicalHeight, LayoutUnit logicalTop) const override;

    ASCIILiteral renderName() const override { return "RenderMeter"_s; }

    // G5 C1. The original bodies of the layout members above, which RenderMeter executes through its typed
    // layout family (rendering/stage/c/NativeControlStageClients.h). The members keep their signatures and
    // forward to the family; these bodies are defined in layout/algorithms/g5/c/RenderMeterLayout.cpp and
    // called only by the integrated family defined next to the others.
    friend class IntegratedNativeControlLayout;

    void updateLogicalWidthImplementation();
    LogicalExtentComputedValues computeLogicalHeightImplementation(LayoutUnit logicalHeight, LayoutUnit logicalTop) const;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_RENDER_OBJECT(RenderMeter, isRenderMeter())
