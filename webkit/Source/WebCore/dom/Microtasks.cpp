/*
 * Copyright (C) 2014 Yoav Weiss (yoav@yoav.ws)
 * Copyright (C) 2015 Akamai Technologies Inc. All rights reserved.
 * Copyright (C) 2023 Apple Inc. All rights reserved.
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
#include "Microtasks.h"

#include "EventLoop.h"
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(MicrotaskQueue);

Ref<MicrotaskQueue> MicrotaskQueue::create(EventLoop& eventLoop)
{
    return adoptRef(*new MicrotaskQueue(eventLoop));
}

MicrotaskQueue::MicrotaskQueue(EventLoop& eventLoop)
    : m_eventLoop(eventLoop)
{
}

MicrotaskQueue::~MicrotaskQueue() = default;

void MicrotaskQueue::append(std::unique_ptr<EventLoopTask>&& task)
{
    m_microtasks.append(WTF::move(task));
}

void MicrotaskQueue::performMicrotaskCheckpoint()
{
    if (m_performingMicrotaskCheckpoint)
        return;

    SetForScope change(m_performingMicrotaskCheckpoint, true);

    // Microtasks queued while running are run in the same checkpoint; those of suspended groups wait, in order.
    Deque<std::unique_ptr<EventLoopTask>> suspendedTasks;
    while (!m_microtasks.isEmpty()) {
        auto task = m_microtasks.takeFirst();
        CheckedPtr group = task->group();
        if (!group || group->isStoppedPermanently())
            continue;
        if (group->isSuspended()) {
            suspendedTasks.append(WTF::move(task));
            continue;
        }
        task->execute();
    }
    m_microtasks = WTF::move(suspendedTasks);

    auto checkpointTasks = std::exchange(m_checkpointTasks, { });
    for (auto& checkpointTask : checkpointTasks) {
        CheckedPtr group = checkpointTask->group();
        if (!group || group->isStoppedPermanently())
            continue;

        if (group->isSuspended()) {
            m_checkpointTasks.append(WTF::move(checkpointTask));
            continue;
        }

        checkpointTask->execute();
    }
}

void MicrotaskQueue::addCheckpointTask(std::unique_ptr<EventLoopTask>&& task)
{
    m_checkpointTasks.append(WTF::move(task));
}

bool MicrotaskQueue::hasMicrotasksForFullyActiveDocument() const
{
    for (auto& task : m_microtasks) {
        auto* group = task->group();
        if (group && !group->isStoppedPermanently() && !group->isSuspended())
            return true;
    }
    return false;
}

} // namespace WebCore
