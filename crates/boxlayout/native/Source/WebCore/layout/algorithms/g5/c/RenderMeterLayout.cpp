/*
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies).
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

// RenderMeter's layout half (G5 C1): the width and the height the theme gives the meter. These are
// RenderMeter member definitions moved here unchanged from rendering/RenderMeter.cpp, which forwards to
// them through IntegratedNativeControlLayout (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where
// each is RenderMeter::<name>Implementation.

#include "config.h"
#include "RenderMeter.h"

#include "HTMLMeterElement.h"
#include "HTMLNames.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderTreeTheme.h"
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/NativeControlStageClients.h>

namespace WebCore {

void RenderMeter::updateLogicalWidthImplementation()
{
    RenderBox::updateLogicalWidth();

    auto frameSize = RenderTreeTheme::singleton().meterSizeForBounds(*this, snappedIntRect(borderBoxRectInContainer()));
    setLogicalWidth(LayoutUnit(isHorizontalWritingMode() ? frameSize.width() : frameSize.height()));
}

RenderBox::LogicalExtentComputedValues RenderMeter::computeLogicalHeightImplementation(LayoutUnit logicalHeight, LayoutUnit logicalTop) const
{
    auto computedValues = RenderBox::computeLogicalHeight(logicalHeight, logicalTop);
    LayoutRect frame = borderBoxRectInContainer();
    if (isHorizontalWritingMode())
        frame.setHeight(computedValues.extent);
    else
        frame.setWidth(computedValues.extent);
    auto frameSize = RenderTreeTheme::singleton().meterSizeForBounds(*this, snappedIntRect(frame));
    computedValues.extent = isHorizontalWritingMode() ? frameSize.height() : frameSize.width();
    return computedValues;
}

} // namespace WebCore
