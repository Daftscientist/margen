/*
 * Copyright (C) 2014 Yoav Weiss (yoav@yoav.ws)
 * Copyright (C) 2015 Akamai Technologies Inc. All rights reserved.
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

#include "EventLoop.h"
#include <wtf/Deque.h>
#include <wtf/Forward.h>
#include <wtf/RefCounted.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

// A plain C++ microtask queue. Each microtask is an EventLoopTask (a Function<void()> bound to a task group),
// so microtasks of suspended groups wait and those of stopped groups are dropped.
class MicrotaskQueue final : public RefCounted<MicrotaskQueue> {
    WTF_MAKE_TZONE_ALLOCATED_EXPORT(MicrotaskQueue, WEBCORE_EXPORT);
public:
    WEBCORE_EXPORT static Ref<MicrotaskQueue> create(EventLoop&);
    WEBCORE_EXPORT ~MicrotaskQueue();

    void append(std::unique_ptr<EventLoopTask>&&);

    // https://html.spec.whatwg.org/multipage/webappapis.html#perform-a-microtask-checkpoint
    WEBCORE_EXPORT void performMicrotaskCheckpoint();

    WEBCORE_EXPORT void addCheckpointTask(std::unique_ptr<EventLoopTask>&&);

    bool isPerformingCheckpoint() const { return m_performingMicrotaskCheckpoint; }
    bool hasMicrotasksForFullyActiveDocument() const;

    bool isScheduledToRun() const { return m_isScheduledToRun; }
    void setIsScheduledToRun(bool value) { m_isScheduledToRun = value; }

private:
    explicit MicrotaskQueue(EventLoop&);

    bool m_performingMicrotaskCheckpoint { false };
    bool m_isScheduledToRun { false };
    WeakPtr<EventLoop> m_eventLoop;

    Deque<std::unique_ptr<EventLoopTask>> m_microtasks;
    EventLoop::TaskVector m_checkpointTasks;
};

} // namespace WebCore
