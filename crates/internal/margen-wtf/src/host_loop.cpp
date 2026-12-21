// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C entry points of the host-driven run loop, declared in margen/wtf.h. src/host_loop.rs wraps them in the
// Rust API (HostLoop, Dispatcher, Timer); another language can bind them directly.
//
// All of them act on WTF's main run loop, the one WebCore's timers and callOnMainThread() use. The thread
// that calls margen_host_loop_attach() first becomes WTF's main thread. Unless a function says otherwise,
// it must be called on that thread.
//
// Times are seconds on WTF's monotonic clock (MonotonicTime, see margen_monotonic_now()), or on the clock
// the host installed with margen_host_loop_set_clock().
//
// Callbacks come with a `context` pointer and, where they may outlive the call, a `drop` function that
// releases the context once the run loop no longer needs it.

#include "config.h"

#include <margen/wtf.h>
#include <wtf/MainThread.h>
#include <wtf/MonotonicTime.h>
#include <wtf/RefCounted.h>
#include <wtf/RunLoop.h>
#include <wtf/Seconds.h>
#include <wtf/glib/ActivityObserver.h>
#include <memory>

// Every C function defined here is declared in margen/wtf.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

static_assert(WTF_RUN_LOOP_USES_GENERIC, "the host-driven run loop needs WTF's generic RunLoop backend");
static_assert(WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS, "WebCore's RunLoopObserver needs activity observers on the host-driven run loop");

namespace {

// A context pointer handed over from another language, released with its `drop` function unless
// ownership is given back with take().
class ForeignContext {
    WTF_MAKE_NONCOPYABLE(ForeignContext);
public:
    ForeignContext(void (*drop)(void*), void* context)
        : m_drop(drop)
        , m_context(context)
    {
    }

    ForeignContext(ForeignContext&& other)
        : m_drop(other.m_drop)
        , m_context(std::exchange(other.m_context, nullptr))
    {
    }

    ~ForeignContext()
    {
        if (m_context && m_drop)
            m_drop(m_context);
    }

    void* get() const { return m_context; }
    void* take() { return std::exchange(m_context, nullptr); }

private:
    void (*m_drop)(void*);
    void* m_context;
};

// A RunLoop::Timer on the main run loop that calls a foreign function each time it fires.
class HostTimer : public RefCounted<HostTimer> {
public:
    static Ref<HostTimer> create(void (*fired)(void*), void (*drop)(void*), void* context)
    {
        return adoptRef(*new HostTimer(fired, drop, context));
    }

    RunLoop::Timer& timer() { return m_timer; }

private:
    HostTimer(void (*fired)(void*), void (*drop)(void*), void* context)
        : m_fired(fired)
        , m_context(drop, context)
        , m_timer(RunLoop::mainSingleton(), "margen_host_timer"_s, [this] {
            // The callback may destroy the timer (margen_host_timer_destroy); keep it alive until it returns.
            Ref protectedThis { *this };
            m_fired(m_context.get());
        })
    {
    }

    void (*m_fired)(void*);
    ForeignContext m_context;
    RunLoop::Timer m_timer;
};

double toSeconds(MonotonicTime time)
{
    return time.secondsSinceEpoch().value();
}

} // namespace

extern "C" {

// The current time on WTF's monotonic clock, in seconds. Any thread.
double margen_monotonic_now(void)
{
    return toSeconds(MonotonicTime::now());
}

// Initializes WTF on the calling thread and makes it WTF's main thread, unless another thread already is.
// Returns whether the calling thread is WTF's main thread.
bool margen_host_loop_attach(void)
{
    WTF::initializeMainThread();
    return isMainThread();
}

// Runs the main run loop's pending work: every timer due at `now`, then the functions dispatched before
// the call (RunLoop::runPendingWork()). Never blocks. Returns false when nothing is scheduled; otherwise
// returns true and stores in *nextDeadline when to call again (`now` when work is already waiting).
bool margen_run_pending_work(double now, double* next_deadline)
{
    auto next = RunLoop::mainSingleton().runPendingWork(MonotonicTime::fromRawSeconds(now));
    if (next.isInfinity())
        return false;
    *next_deadline = toSeconds(next);
    return true;
}

// Sets the function the main run loop calls, from any thread, when it has new work for the host: a
// function was dispatched, or a timer now fires before every other one. `wake` must be thread-safe and
// must only tell the host's thread to call margen_run_pending_work(). A null `wake` removes it. `drop`
// releases `context` when the function is replaced, from whichever thread last used it.
void margen_host_loop_set_waker(margen_host_callback wake, margen_host_callback drop, void* context)
{
    if (!wake) {
        RunLoop::setWakeUpCallback(nullptr);
        if (context && drop)
            drop(context);
        return;
    }
    RunLoop::setWakeUpCallback([wake, foreign = ForeignContext(drop, context)] {
        wake(foreign.get());
    });
}

// Sets the clock that timers on the main run loop are scheduled against (RunLoop::setClock()). `now`
// returns seconds and may be called from any thread that starts a timer. A null `now` restores WTF's
// monotonic clock. Install it before starting timers: deadlines already scheduled are not recomputed.
void margen_host_loop_set_clock(margen_host_clock now, margen_host_callback drop, void* context)
{
    if (!now) {
        RunLoop::mainSingleton().setClock(nullptr);
        if (context && drop)
            drop(context);
        return;
    }
    RunLoop::mainSingleton().setClock([now, foreign = ForeignContext(drop, context)] {
        return MonotonicTime::fromRawSeconds(now(foreign.get()));
    });
}

// The current time on the main run loop's clock, in seconds. Any thread.
double margen_host_loop_now(void)
{
    return toSeconds(RunLoop::mainSingleton().currentTime());
}

// Queues `call(context)` to run on the main thread during a later margen_run_pending_work() call, after
// the functions queued before it. Any thread, once the loop is attached. `call` takes ownership of
// `context`; if the function never runs, `drop(context)` is called instead.
void margen_host_loop_dispatch(margen_host_callback call, margen_host_callback drop, void* context)
{
    RunLoop::mainSingleton().dispatch([call, foreign = ForeignContext(drop, context)]() mutable {
        call(foreign.take());
    });
}

// A timer on the main run loop calling `fired(context)` each time it fires; `drop(context)` runs when it
// is destroyed. Main thread only, like every margen_host_timer_* function.
margen_host_timer* margen_host_timer_create(margen_host_callback fired, margen_host_callback drop, void* context)
{
    return reinterpret_cast<margen_host_timer*>(&HostTimer::create(fired, drop, context).leakRef());
}

static HostTimer& hostTimer(margen_host_timer* timer)
{
    return *reinterpret_cast<HostTimer*>(timer);
}

// Starts (or restarts) the timer to fire `seconds` from now on the loop's clock, once or every `seconds`.
void margen_host_timer_start(margen_host_timer* timer, double seconds, bool repeating)
{
    auto interval = Seconds(seconds);
    if (repeating)
        hostTimer(timer).timer().startRepeating(interval);
    else
        hostTimer(timer).timer().startOneShot(interval);
}

void margen_host_timer_stop(margen_host_timer* timer)
{
    hostTimer(timer).timer().stop();
}

bool margen_host_timer_is_active(margen_host_timer* timer)
{
    return hostTimer(timer).timer().isActive();
}

// Lower values fire first among the timers due in one margen_run_pending_work() call (default 0).
void margen_host_timer_set_priority(margen_host_timer* timer, int priority)
{
    hostTimer(timer).timer().setPriority(priority);
}

// Stops the timer and releases it. If called from the timer's own callback, the timer is freed when the
// callback returns.
void margen_host_timer_destroy(margen_host_timer* timer)
{
    auto& host = hostTimer(timer);
    host.timer().stop();
    host.deref();
}

// An observer of the main run loop's activity (the hook WebCore::RunLoopObserver is built on): calls
// `fired(context)` on the main thread each time the loop does any of `activities`, a bit set of
// RunLoop::Activity values (BeforeWaiting 1, Entry 2, Exit 4, AfterWaiting 8). During
// margen_run_pending_work() Entry and AfterWaiting come before the pass's work, BeforeWaiting and Exit after
// it, and an observer watching several of them is called once per time. Observers with a lower `order` are
// called first. A one-shot observer stops after its first call. Main thread only; `drop(context)` runs
// when the observer is destroyed or has stopped itself.
margen_host_observer* margen_host_observer_create(uint8_t activities, uint8_t order, bool repeating, margen_host_callback fired, margen_host_callback drop, void* context)
{
    auto foreign = std::make_shared<ForeignContext>(drop, context);
    OptionSet<RunLoop::Activity> activitySet;
    for (auto activity : { RunLoop::Activity::BeforeWaiting, RunLoop::Activity::Entry, RunLoop::Activity::Exit, RunLoop::Activity::AfterWaiting }) {
        if (activities & static_cast<uint8_t>(activity))
            activitySet.add(activity);
    }
    auto observer = ActivityObserver::create(RunLoop::mainSingleton(), repeating, order, activitySet, [fired, foreign = WTF::move(foreign)] {
        fired(foreign->get());
    });
    observer->start();
    return reinterpret_cast<margen_host_observer*>(&observer.leakRef());
}

// Stops the observer and releases it; no further calls, and its context is dropped. Safe from the
// observer's own callback.
void margen_host_observer_destroy(margen_host_observer* observer)
{
    auto& activityObserver = *reinterpret_cast<ActivityObserver*>(observer);
    activityObserver.stop();
    activityObserver.deref();
}

} // extern "C"
