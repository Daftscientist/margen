/*
 * Copyright (C) 2006, 2007, 2008, 2009, 2010 Apple Inc. All rights reserved.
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
#include "RenderSlider.h"

#include "ElementInlinesLight.h"
#include "HTMLInputElement.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include <WebCore/ControlStageState.h>
#include <WebCore/NativeControlStageClients.h>
#include <wtf/MathExtras.h>
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSlider);

const int RenderSlider::defaultTrackLength = 129;

RenderSlider::RenderSlider(HTMLInputElement& element, Style::ComputedStyle&& style)
    : RenderFlexibleBox(Type::Slider, element, WTF::move(style))
{
    // We assume RenderSlider works only with <input type=range>.
    ASSERT(element.isRangeControl());
    ASSERT(isRenderSlider());
}

RenderSlider::~RenderSlider() = default;

HTMLInputElement& NODELETE RenderSlider::element() const
{
    return downcast<HTMLInputElement>(nodeForNonAnonymous());
}

std::pair<LayoutUnit, LayoutUnit> RenderSlider::computeIntrinsicLogicalWidths() const
{
    return nativeControlLayoutClient(*this).computeIntrinsicLogicalWidths(*this);
}

void RenderSlider::computeIntrinsicLogicalWidthContributions()
{
    nativeControlLayoutClient(*this).computeIntrinsicLogicalWidthContributions(*this);
}

bool RenderSlider::inDragMode() const
{
    return protect(protect(element())->sliderThumbElement())->active();
}

double RenderSlider::valueRatio() const
{
    Ref element = this->element();

    auto min = element->minimum();
    auto max = element->maximum();
    auto value = element->valueAsNumber();

    if (max <= min)
        return 0;
    return (value - min) / (max - min);
}

} // namespace WebCore
