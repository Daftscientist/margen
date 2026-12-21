/*
 * Copyright (C) 2016 Konstantin Tokavev <annulen@yandex.ru>
 * Copyright (C) 2016 Yusuke Suzuki <utatane.tea@gmail.com>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include <wtf/RunLoop.h>

// The generic backend: WTF's own timer queue, which a thread can run itself (run(), cycle()) or which a
// host can drive without blocking (runPendingWork()). Margen compiles it on GLib ports too, see
// WTF_RUN_LOOP_USES_GENERIC in RunLoop.h.
#if WTF_RUN_LOOP_USES_GENERIC

#include <algorithm>
#include <wtf/DataLog.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/ProcessID.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/Threading.h>

#if WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS
#include <wtf/BubbleSort.h>
#include <wtf/glib/ActivityObserver.h>
#endif

namespace WTF {

static constexpr bool report = false;

class RunLoop::TimerBase::ScheduledTask final : public ThreadSafeRefCounted<ScheduledTask>, public RedBlackTree<ScheduledTask, MonotonicTime>::ThreadSafeNode {
    WTF_MAKE_TZONE_ALLOCATED(ScheduledTask);
    WTF_MAKE_NONCOPYABLE(ScheduledTask);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(ScheduledTask);
public:
    static Ref<ScheduledTask> create(RunLoop::TimerBase& timer)
    {
        return adoptRef(*new ScheduledTask(timer));
    }

    void fired()
    {
        if (!isActive())
            return;

        if (!m_isRepeating)
            deactivate();

        if (isActive())
            updateReadyTime();

        m_timer.fired();
    }

    MonotonicTime scheduledTimePoint() const
    {
        return m_scheduledTimePoint;
    }

    void updateReadyTime()
    {
        ASSERT(!isScheduled());
        m_scheduledTimePoint = m_timer.m_runLoop->currentTime();
        if (!m_fireInterval)
            return;
        m_scheduledTimePoint += m_fireInterval;
    }

    MonotonicTime key() const
    {
        return scheduledTimePoint();
    }

    bool isScheduled() const
    {
        return m_isScheduled;
    }

    void setScheduled(bool flag)
    {
        m_isScheduled = flag;
    }

    bool isActive() const
    {
        return m_isActive.load();
    }

    void activate(Seconds interval, bool repeating)
    {
        m_fireInterval = interval;
        m_isRepeating = repeating;
        updateReadyTime();
        m_isActive.store(true);
    }

    void deactivate()
    {
        m_isActive.store(false);
    }

    // Written and read with the run loop's m_loopLock held.
    int priority() const { return m_priority; }
    void setPriority(int priority) { m_priority = priority; }

private:
    ScheduledTask(RunLoop::TimerBase& timer)
        : m_timer(timer)
    {
    }

    RunLoop::TimerBase& m_timer;
    MonotonicTime m_scheduledTimePoint;
    Seconds m_fireInterval;
    std::atomic<bool> m_isActive { };
    bool m_isRepeating { };
    bool m_isScheduled { };
    int m_priority { 0 };
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(RunLoop::TimerBase::ScheduledTask);

RunLoop::RunLoop() = default;

RunLoop::~RunLoop()
{
    Locker locker { m_loopLock };
    m_shutdown = true;
    m_readyToRun.notifyOne();

    // Here is running main loops. Wait until all the main loops are destroyed.
    if (!m_mainLoops.isEmpty())
        m_stopCondition.wait(m_loopLock);
}

Vector<Ref<RunLoop::TimerBase::ScheduledTask>> RunLoop::takeDueTimersWithLock(MonotonicTime now)
{
    Vector<Ref<TimerBase::ScheduledTask>> dueTimers;
    while (!m_schedules.isEmpty()) {
        auto task = m_schedules.first();
        if (task->scheduledTimePoint() > now)
            break;
        unscheduleWithLock(*task);
        dueTimers.append(Ref(*task));
    }
    // Like GLib, which dispatches ready sources by priority. The sort is stable, so timers of one priority
    // keep the schedule's order: earliest deadline first, and the order they were started for equal
    // deadlines (RedBlackTree inserts equal keys after the existing ones).
    std::stable_sort(dueTimers.begin(), dueTimers.end(), [](auto& a, auto& b) {
        return a->priority() < b->priority();
    });
    return dueTimers;
}

void RunLoop::fireTimers(Vector<Ref<TimerBase::ScheduledTask>>&& dueTimers)
{
    for (auto& task : dueTimers) {
        task->fired();

        Locker locker { m_loopLock };
        // It is possible the task is already scheduled while executing fired().
        if (task->isActive() && !task->isScheduled()) {
            // Reschedule because the timer requires repeating.
            // Since we will query the timers' time points before sleeping,
            // we do not call wakeUp() here.
            scheduleWithLock(task.get());
        }
    }
}

inline bool RunLoop::populateTasks(RunMode runMode, Status& statusOfThisLoop, Vector<Ref<TimerBase::ScheduledTask>>& firedTimers)
{
    Locker locker { m_loopLock };

    if (runMode == RunMode::Drain) {
        MonotonicTime sleepUntil = MonotonicTime::infinity();
        if (!m_schedules.isEmpty())
            sleepUntil = m_schedules.first()->scheduledTimePoint();

        m_readyToRun.waitUntil(m_loopLock, sleepUntil, [&] {
            return m_shutdown || m_pendingTasks || statusOfThisLoop == Status::Stopping;
        });
    }

    if (statusOfThisLoop == Status::Stopping || m_shutdown) {
        m_mainLoops.removeLast();
        if (m_mainLoops.isEmpty())
            m_stopCondition.notifyOne();
        return false;
    }
    m_pendingTasks = false;
    if (runMode == RunMode::Iterate)
        statusOfThisLoop = Status::Stopping;

    // Check expired timers.
    firedTimers = takeDueTimersWithLock(currentTime());

    return true;
}

void RunLoop::runImpl(RunMode runMode)
{
    ASSERT(this == &RunLoop::currentSingleton());

    if constexpr (report) {
        static LazyNeverDestroyed<Timer> reporter;
        static OnceFlag onceKey;
        callOnce(onceKey, [&] {
            reporter.construct(*this, "RunLoop::runImpl::Reporter"_s, [this] {
                unsigned count = 0;
                unsigned active = 0;
                for (auto task = m_schedules.first(); task; task = task->successor()) {
                    count++;
                    if (task->isActive())
                        active++;
                }

                dataLogF("[RunLoop][pid %d main %s] m_schedules size %u active %u\n",
                    getCurrentProcessID(),
                    (isMain() ? "true" : "false"),
                    count,
                    active);
            });
            reporter->startRepeating(30_s);
            dataLogF("[RunLoop][pid %d main %s] Reporter installed\n",
                getCurrentProcessID(),
                (isMain() ? "true" : "false"));
        });
    }

    Status statusOfThisLoop = Status::Clear;
    {
        Locker locker { m_loopLock };
        m_mainLoops.append(&statusOfThisLoop);
    }

    // Activities as GLib's loop reports them: Entry and Exit around a run() (cycle() is a single
    // iteration of one), BeforeWaiting and AfterWaiting around each wait for work.
    if (runMode == RunMode::Drain)
        notifyActivities(Activity::Entry);

    Vector<Ref<TimerBase::ScheduledTask>> firedTimers;
    while (true) {
        notifyActivities(Activity::BeforeWaiting);
        bool shouldRun = populateTasks(runMode, statusOfThisLoop, firedTimers);
        notifyActivities(Activity::AfterWaiting);
        if (!shouldRun) {
            if (runMode == RunMode::Drain)
                notifyActivities(Activity::Exit);
            return;
        }

        // Dispatch scheduled timers.
        fireTimers(std::exchange(firedTimers, { }));
        performWork();
    }
}

MonotonicTime RunLoop::runPendingWork(MonotonicTime now)
{
    ASSERT(isCurrent());
    // One pass is one trip through the loop: it starts when the host stopped waiting (Entry, AfterWaiting)
    // and ends when the host goes back to waiting (BeforeWaiting, Exit). Observers are told once per pass,
    // so one that watches both BeforeWaiting and Exit (the default of WebCore::RunLoopObserver) is not called
    // twice. Only the outermost pass counts, should an observer or a timer call runPendingWork() again.
    bool isOutermostPass = !m_runPendingWorkDepth;
    ++m_runPendingWorkDepth;
    if (isOutermostPass)
        notifyActivities({ Activity::AfterWaiting, Activity::Entry });

    Vector<Ref<TimerBase::ScheduledTask>> dueTimers;
    {
        Locker locker { m_loopLock };
        m_pendingTasks = false;
        dueTimers = takeDueTimersWithLock(now);
    }
    fireTimers(WTF::move(dueTimers));
    performWork();
    // Still counted as inside the pass: work an observer starts is covered by the deadline returned below.
    if (isOutermostPass)
        notifyActivities({ Activity::BeforeWaiting, Activity::Exit });

    --m_runPendingWorkDepth;

    if (hasPendingFunctions())
        return now;
    Locker locker { m_loopLock };
    if (m_schedules.isEmpty())
        return MonotonicTime::infinity();
    // A deadline at or before `now` (a repeating timer with a zero interval, or one started with no delay
    // while this ran) means: call again right away.
    return std::max(m_schedules.first()->scheduledTimePoint(), now);
}

#if WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS

void RunLoop::observeActivity(const Ref<ActivityObserver>& observer)
{
    {
        Locker locker { m_activityObserversLock };
        ASSERT(!m_activityObservers.contains(observer));
        m_activityObservers.append(observer);
        m_activities.add(observer->activities());

        if (m_activityObservers.size() > 1) {
            // We use bubble sort here because the input is always sorted already. See BubbleSort.h.
            WTF::bubbleSort(m_activityObservers.mutableSpan(), [](const auto& a, const auto& b) {
                return a->order() < b->order();
            });
        }
    }

    // Like GLib's loop: have the loop run once, so that an observer registered while the host is idle
    // is called at the next BeforeWaiting instead of whenever other work happens to arrive.
    wakeUp();
}

void RunLoop::unobserveActivity(const Ref<ActivityObserver>& observer)
{
    Locker locker { m_activityObserversLock };
    ASSERT(m_activityObservers.contains(observer));
    m_activityObservers.removeFirst(observer);
    m_activities.remove(observer->activities());
}

void RunLoop::notifyActivities(OptionSet<Activity> activities)
{
    // Collect the observers to be notified, in order, while holding the lock.
    ActivityObservers observersToBeNotified;
    {
        Locker locker { m_activityObserversLock };
        if (m_activityObservers.isEmpty())
            return;

        bool anyObserved = false;
        for (auto activity : activities)
            anyObserved |= m_activities.contains(activity);
        if (!anyObserved)
            return;

        for (auto& observer : m_activityObservers) {
            if (observer->activities().containsAny(activities))
                observersToBeNotified.append(observer);
        }
    }

    // Notify them without holding the lock: observers may add and remove observers.
    for (auto& observer : observersToBeNotified)
        observer->notify();
}

#else

void RunLoop::notifyActivities(OptionSet<Activity>)
{
}

#endif // WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS

bool RunLoop::hasPendingFunctions()
{
    // Functions left over by suspendFunctionDispatchForCurrentCycle() stay in m_currentIteration.
    if (!m_currentIteration.isEmpty())
        return true;
    Locker locker { m_nextIterationLock };
    return !m_nextIteration.isEmpty();
}

void RunLoop::setClock(Function<MonotonicTime()>&& clock)
{
    Function<MonotonicTime()> previous;
    {
        Locker locker { m_clockLock };
        previous = std::exchange(m_clock, WTF::move(clock));
    }
    // `previous` is destroyed here, outside the lock.
}

MonotonicTime RunLoop::currentTime() const
{
    Locker locker { m_clockLock };
    return m_clock ? m_clock() : MonotonicTime::now();
}

void RunLoop::run()
{
    RunLoop::currentSingleton().runImpl(RunMode::Drain);
}

void RunLoop::setWakeUpCallback(WTF::Function<void()>&& function)
{
    auto& runLoop = RunLoop::currentSingleton();
    RefPtr<SharedTask<void()>> callback;
    if (function)
        callback = createSharedTask<void()>(WTF::move(function));
    {
        Locker locker { runLoop.m_loopLock };
        std::swap(runLoop.m_wakeUpCallback, callback);
    }
    // The previous callback is released here, outside the lock.
}

// RunLoop operations are thread-safe. These operations can be called from outside of the RunLoop's thread.
// For example, WorkQueue::{dispatch, dispatchAfter} call the operations of the WorkQueue thread's RunLoop
// from the caller's thread.

void RunLoop::stop()
{
    Locker locker { m_loopLock };
    if (m_mainLoops.isEmpty())
        return;

    Status* status = m_mainLoops.last();
    if (*status != Status::Stopping) {
        *status = Status::Stopping;
        m_readyToRun.notifyOne();
    }
}

void RunLoop::wakeUpWithLock()
{
    m_pendingTasks = true;
    m_readyToRun.notifyOne();
}

RefPtr<SharedTask<void()>> RunLoop::wakeUpCallbackToCallWithLock()
{
    // Wake-ups from inside runPendingWork() on the run loop's own thread are already reflected in the
    // deadline it returns. m_runPendingWorkDepth is only read on that thread.
    if (isCurrent() && m_runPendingWorkDepth)
        return nullptr;
    return m_wakeUpCallback;
}

void RunLoop::wakeUp()
{
    RefPtr<SharedTask<void()>> callback;
    {
        Locker locker { m_loopLock };
        wakeUpWithLock();
        callback = wakeUpCallbackToCallWithLock();
    }
    // Called without the lock, so that the host's callback may dispatch, start timers or query the loop.
    if (callback)
        callback->run();
}

RunLoop::CycleResult RunLoop::cycle(RunLoopMode)
{
    RunLoop::currentSingleton().runImpl(RunMode::Iterate);
    return CycleResult::Continue;
}

void RunLoop::scheduleWithLock(TimerBase::ScheduledTask& task)
{
    if (!task.isScheduled()) {
        m_schedules.insert(&task);
        task.setScheduled(true);
    }
}

void RunLoop::unscheduleWithLock(TimerBase::ScheduledTask& task)
{
    if (task.isScheduled()) {
        m_schedules.remove(&task);
        task.setScheduled(false);
    }
}

// Since RunLoop does not own the registered TimerBase,
// TimerBase and its owner should manage these lifetime.
RunLoop::TimerBase::TimerBase(Ref<RunLoop>&& runLoop, ASCIILiteral description)
    : m_runLoop(WTF::move(runLoop))
    , m_description(description)
    , m_scheduledTask(ScheduledTask::create(*this))
{
}

RunLoop::TimerBase::~TimerBase()
{
    // An active timer must be stopped/destroyed on its run loop's thread: fired() runs the timer's
    // callback on that thread without holding m_loopLock, and the TimerBase is not ref-counted, so
    // tearing it down from another thread races with the in-flight callback and risks a use-after-free.
    // (Starting a timer cross-thread is safe and supported -- that is how dispatch()/dispatchAfter()
    // schedule work onto another run loop.)
    if (m_scheduledTask->isActive())
        releaseAssertIsCurrent(m_runLoop);
    Locker locker { m_runLoop->m_loopLock };
    stopWithLock();
}

void RunLoop::TimerBase::start(Seconds interval, bool repeating)
{
    RefPtr<SharedTask<void()>> callback;
    {
        Locker locker { m_runLoop->m_loopLock };
        stopWithLock();
        m_scheduledTask->activate(interval, repeating);
        m_runLoop->scheduleWithLock(m_scheduledTask.get());
        m_runLoop->wakeUpWithLock();
        // The host only needs waking when the time it must next run moves earlier: when this timer is
        // now the first to fire.
        if (m_runLoop->m_schedules.first() == m_scheduledTask.ptr())
            callback = m_runLoop->wakeUpCallbackToCallWithLock();
    }
    if (callback)
        callback->run();
}

void RunLoop::TimerBase::setPriority(int priority)
{
    Locker locker { m_runLoop->m_loopLock };
    m_scheduledTask->setPriority(priority);
}

void RunLoop::TimerBase::stopWithLock()
{
    m_runLoop->unscheduleWithLock(m_scheduledTask.get());
    m_scheduledTask->deactivate();
}

void RunLoop::TimerBase::stop()
{
    Locker locker { m_runLoop->m_loopLock };
    if (m_scheduledTask->isActive())
        releaseAssertIsCurrent(m_runLoop);
    stopWithLock();
}

bool RunLoop::TimerBase::isActive() const
{
    Locker locker { m_runLoop->m_loopLock };
    return isActiveWithLock();
}

bool RunLoop::TimerBase::isActiveWithLock() const
{
    return m_scheduledTask->isActive();
}

Seconds RunLoop::TimerBase::secondsUntilFire() const
{
    Locker locker { m_runLoop->m_loopLock };
    if (isActiveWithLock())
        return std::max<Seconds>(m_scheduledTask->scheduledTimePoint() - m_runLoop->currentTime(), 0_s);
    return 0_s;
}

} // namespace WTF

#endif // WTF_RUN_LOOP_USES_GENERIC
