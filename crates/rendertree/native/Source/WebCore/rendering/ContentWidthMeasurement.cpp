// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
#include "config.h"
#include "ContentWidthMeasurement.h"

#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "RenderTable.h"
#include "RenderTableCell.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <utility>
#include <wtf/NeverDestroyed.h>
#include <wtf/WeakHashSet.h>

namespace WebCore {

// The innermost container that is being measured, and the box in it that is finding its answer now, if its padding depends on this.
static const RenderBox* measuredContainer = nullptr;
static const RenderBox* answeringBox = nullptr;

// The boxes with a padding in percent that have answered in the outermost measurement.
static SingleThreadWeakHashSet<const RenderBox>& answeredBoxes()
{
    static NeverDestroyed<SingleThreadWeakHashSet<const RenderBox>> boxes;
    return boxes;
}

static void forgetAnswer(const RenderBox& box)
{
    // Only the box itself: what the containers around it have found out stays right.
    const_cast<RenderBox&>(box).invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
}

static bool hasPaddingInPercentOfMeasuredWidth(const RenderBox& box)
{
    if (!measuredContainer)
        return false;
    auto& style = box.style();
    if (!style.paddingStart().isPercentOrCalculated() && !style.paddingEnd().isPercentOrCalculated())
        return false;
    // The containing block of a cell is its section, but it is the table that is measured.
    CheckedPtr cell = dynamicDowncast<RenderTableCell>(box);
    const RenderBox* container = cell ? cell->table() : box.containingBlock();
    // A box with another writing mode takes its padding from the other side of the container.
    return container == measuredContainer && box.isHorizontalWritingMode() == measuredContainer->isHorizontalWritingMode();
}

ContentWidthMeasurement::ContentWidthMeasurement(const RenderBox& container)
    : m_outerContainer(std::exchange(measuredContainer, &container))
    , m_outerAnswering(std::exchange(answeringBox, nullptr))
{
}

ContentWidthMeasurement::~ContentWidthMeasurement()
{
    measuredContainer = m_outerContainer;
    answeringBox = m_outerAnswering;
    if (measuredContainer || answeredBoxes().isEmptyIgnoringNullReferences())
        return;
    for (auto& box : answeredBoxes())
        forgetAnswer(box);
    answeredBoxes().clear();
}

void ContentWidthMeasurement::prepareToAnswer(const RenderBox& box)
{
    if (hasPaddingInPercentOfMeasuredWidth(box) && answeredBoxes().add(box).isNewEntry)
        forgetAnswer(box);
}

ContentWidthMeasurement::Answer::Answer(const RenderBox& box)
    : m_outerAnswering(std::exchange(answeringBox, hasPaddingInPercentOfMeasuredWidth(box) ? &box : nullptr))
{
}

ContentWidthMeasurement::Answer::~Answer()
{
    answeringBox = m_outerAnswering;
}

bool ContentWidthMeasurement::isAnswering(const RenderBox& box)
{
    return answeringBox == &box;
}

} // namespace WebCore
