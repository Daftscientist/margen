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

#include "config.h"
#include "RenderProgress.h"

#include "HTMLProgressElement.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderTreeTheme.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <WebCore/ControlStageState.h>
#include <WebCore/NativeControlStageClients.h>
#include <wtf/RefPtr.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderProgress);

RenderProgress::RenderProgress(HTMLElement& element, Style::ComputedStyle&& style)
    : RenderBlockFlow(Type::Progress, element, WTF::move(style))
    , m_position(HTMLProgressElement::InvalidPosition)
    , m_animationTimer(*this, &RenderProgress::animationTimerFired)
{
    ASSERT(isRenderProgress());
}

RenderProgress::~RenderProgress() = default;

void RenderProgress::willBeDestroyed()
{
    m_animationTimer.stop();
    RenderBlockFlow::willBeDestroyed();
}

void RenderProgress::updateFromElement()
{
    RefPtr element = progressElement();
    if (m_position == element->position())
        return;
    m_position = element->position();

    updateAnimationState();
    repaint();
    RenderBlockFlow::updateFromElement();
}

RenderBox::LogicalExtentComputedValues RenderProgress::computeLogicalHeight(LayoutUnit logicalHeight, LayoutUnit logicalTop) const
{
    return nativeControlLayoutClient(*this).computeLogicalHeight(*this, logicalHeight, logicalTop);
}

double RenderProgress::animationProgress() const
{
    auto duration = RenderTreeTheme::singleton().animationDurationForProgressBar();
    ASSERT(duration > 0_s);
    return m_animating ? (fmod((MonotonicTime::now() - m_animationStartTime).seconds(), duration.seconds()) / duration.seconds()) : 0;
}

bool RenderProgress::isDeterminate() const
{
    return (HTMLProgressElement::IndeterminatePosition != position()
            && HTMLProgressElement::InvalidPosition != position());
}

void RenderProgress::animationTimerFired()
{
    // FIXME: Ideally obtaining the repeat interval from Page is not RenderTheme-specific, but it
    // currently is as it also determines whether we animate at all.
    auto repeatInterval = RenderTreeTheme::singleton().animationRepeatIntervalForProgressBar(*this);

    repaint();
    if (!m_animationTimer.isActive() && m_animating)
        m_animationTimer.startOneShot(repeatInterval);
}

void RenderProgress::updateAnimationState()
{
    auto repeatInterval = RenderTreeTheme::singleton().animationRepeatIntervalForProgressBar(*this);

    bool animating = style().hasUsedAppearance() && repeatInterval > 0_s && !isDeterminate();
    if (animating == m_animating)
        return;

    m_animating = animating;
    if (m_animating) {
        m_animationStartTime = MonotonicTime::now();
        m_animationTimer.startOneShot(repeatInterval);
    } else
        m_animationTimer.stop();
}

HTMLProgressElement* NODELETE RenderProgress::progressElement() const
{
    if (!element())
        return nullptr;

    if (auto* progressElement = dynamicDowncast<HTMLProgressElement>(*element()))
        return progressElement;

    ASSERT(element()->shadowHost());
    return downcast<HTMLProgressElement>(element()->shadowHost());
}    

} // namespace WebCore

