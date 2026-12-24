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

// RenderProgress's layout half (G5 C1): the height the theme gives the progress bar. This is a
// RenderProgress member definition moved here unchanged from rendering/RenderProgress.cpp, which forwards
// to it through IntegratedNativeControlLayout (layout/algorithms/g5/c/NativeControlLayoutFamily.cpp), where
// it is RenderProgress::computeLogicalHeightImplementation.

#include "config.h"
#include "RenderProgress.h"

#include "HTMLProgressElement.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderTreeTheme.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/RefPtr.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/NativeControlStageClients.h>

namespace WebCore {

RenderBox::LogicalExtentComputedValues RenderProgress::computeLogicalHeightImplementation(LayoutUnit logicalHeight, LayoutUnit logicalTop) const
{
    auto computedValues = RenderBox::computeLogicalHeight(logicalHeight, logicalTop);
    LayoutRect frame = borderBoxRectInContainer();
    if (isHorizontalWritingMode())
        frame.setHeight(computedValues.extent);
    else
        frame.setWidth(computedValues.extent);
    IntSize frameSize = RenderTreeTheme::singleton().progressBarRectForBounds(*this, snappedIntRect(frame)).size();
    computedValues.extent = isHorizontalWritingMode() ? frameSize.height() : frameSize.width();
    return computedValues;
}

} // namespace WebCore
