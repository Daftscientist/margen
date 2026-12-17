/*
 * Copyright (C) 2010-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies)
 * Portions Copyright (c) 2010 Motorola Mobility, Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <functional>
#include <wtf/CheckedPtr.h>
#include <wtf/Condition.h>
#include <wtf/Deque.h>
#include <wtf/Forward.h>
#include <wtf/FunctionDispatcher.h>
#include <wtf/HashMap.h>
#include <wtf/Lock.h>
#include <wtf/Observer.h>
#include <wtf/RetainPtr.h>
#include <wtf/Seconds.h>
#include <wtf/ThreadSafetyAnalysis.h>
#include <wtf/ThreadingEnums.h>
#include <wtf/ThreadingPrimitives.h>
#include <wtf/TypeTraits.h>
#include <wtf/WeakHashSet.h>
#include <wtf/text/WTFString.h>

#if USE(CF)
#include <CoreFoundation/CFRunLoop.h>
#endif

// Margen: which backend RunLoop uses.
//
// PlatformUse.h picks GLib's main loop for GLib ports (USE(GLIB_EVENT_LOOP)). In Margen no library owns
// the event loop: the application embedding it (the "host": a native window, a game engine, a test)
// drives time by calling RunLoop::runPendingWork(now) and waiting until the deadline it returns. The
// generic backend (generic/RunLoopGeneric.cpp) can be driven that way, so GLib ports of this fork compile
// it instead of glib/RunLoopGLib.cpp. Only the run loop changes; WTF's other GLib helpers stay as they are.
// A build that wants GLib's main loop back defines USE_MARGEN_HOST_EVENT_LOOP to 0 and compiles
// glib/RunLoopGLib.cpp (and the GLib-only users of RunLoop::mainContext(), such as glib/GSocketMonitor.cpp)
// instead of generic/RunLoopGeneric.cpp.
#if USE(GLIB_EVENT_LOOP) && !defined(USE_MARGEN_HOST_EVENT_LOOP)
#define USE_MARGEN_HOST_EVENT_LOOP 1
#endif

#if USE(GLIB_EVENT_LOOP) && !USE(MARGEN_HOST_EVENT_LOOP)
#define WTF_RUN_LOOP_USES_GLIB 1
#else
#define WTF_RUN_LOOP_USES_GLIB 0
#endif

#if USE(GENERIC_EVENT_LOOP) || (USE(GLIB_EVENT_LOOP) && USE(MARGEN_HOST_EVENT_LOOP))
#define WTF_RUN_LOOP_USES_GENERIC 1
#else
#define WTF_RUN_LOOP_USES_GENERIC 0
#endif

// Margen: RunLoop::Activity observers (the hook behind WebCore::RunLoopObserver, see glib/ActivityObserver.h).
// GLib's loop notifies them around each iteration; the generic loop does around each runPendingWork() pass. They
// exist on both because ActivityObserver and WebCore's RunLoopObserver are keyed on USE(GLIB_EVENT_LOOP), which
// stays true when Margen swaps GLib's run loop for the generic one.
#if WTF_RUN_LOOP_USES_GLIB || (WTF_RUN_LOOP_USES_GENERIC && USE(GLIB_EVENT_LOOP))
#define WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS 1
#else
#define WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS 0
#endif

#if WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS
#include <wtf/OptionCountedSet.h>
#endif

#if WTF_RUN_LOOP_USES_GLIB
#include <wtf/glib/GRefPtr.h>
#endif

#if WTF_RUN_LOOP_USES_GENERIC
#include <wtf/MonotonicTime.h>
#include <wtf/RedBlackTree.h>
#include <wtf/SharedTask.h>
#endif

namespace WTF {

template<typename, CanBeGCThread> class ThreadSpecific;

#if WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS
class ActivityObserver;
#endif

#if USE(COCOA_EVENT_LOOP)
class SchedulePair;
struct SchedulePairHash;
using SchedulePairHashSet = HashSet<Ref<SchedulePair>, SchedulePairHash>;
#endif

#if USE(CF)
using RunLoopMode = CFStringRef;
#define DefaultRunLoopMode kCFRunLoopDefaultMode
#else
using RunLoopMode = unsigned;
#define DefaultRunLoopMode 0
#endif

#if !PLATFORM(COCOA)
// Classes that offer Timers should be ref-counted of CanMakeCheckedPtr. Please do not add new exceptions.
template<typename T> struct IsDeprecatedTimerSmartPointerException : std::false_type { };
#endif

class WTF_CAPABILITY("is current") RunLoop final : public GuaranteedSerialFunctionDispatcher {
    WTF_MAKE_NONCOPYABLE(RunLoop);
public:
    // Must be called from the main thread.
    WTF_EXPORT_PRIVATE static void initializeMain();
#if USE(WEB_THREAD)
    WTF_EXPORT_PRIVATE static void initializeWeb();
#endif

    WTF_EXPORT_PRIVATE static RunLoop& currentSingleton();
    WTF_EXPORT_PRIVATE static RunLoop& NODELETE mainSingleton();
#if USE(WEB_THREAD)
    WTF_EXPORT_PRIVATE static RunLoop& webSingleton();
    WTF_EXPORT_PRIVATE static RunLoop* webIfExists();
#endif
    WTF_EXPORT_PRIVATE static Ref<RunLoop> create(ASCIILiteral threadName, ThreadType = ThreadType::Unknown, ThreadQOS = ThreadQOS::UserInitiated);

    static bool isMain() { return mainSingleton().isCurrent(); }
    WTF_EXPORT_PRIVATE bool isCurrent() const final;
    WTF_EXPORT_PRIVATE ~RunLoop() final;

    WTF_EXPORT_PRIVATE void dispatch(Function<void()>&&) final;
#if USE(COCOA_EVENT_LOOP)
    WTF_EXPORT_PRIVATE static void dispatch(const SchedulePairHashSet&, Function<void()>&&);
#endif

    WTF_EXPORT_PRIVATE static void run();
    WTF_EXPORT_PRIVATE void stop();
    WTF_EXPORT_PRIVATE void wakeUp();

    WTF_EXPORT_PRIVATE void suspendFunctionDispatchForCurrentCycle();

    enum class CycleResult { Continue, Stop };
    WTF_EXPORT_PRIVATE CycleResult static cycle(RunLoopMode = DefaultRunLoopMode);

    WTF_EXPORT_PRIVATE void threadWillExit();

    enum class Activity : uint8_t {
        BeforeWaiting   = 1 << 0,
        Entry           = 1 << 1,
        Exit            = 1 << 2,
        AfterWaiting    = 1 << 3
    };

#if WTF_RUN_LOOP_USES_GLIB
    WTF_EXPORT_PRIVATE GMainContext* mainContext() const { return m_mainContext.get(); }

    // Event observers (only used for PageTimelineAgent)
    enum class Event : bool {
        WillDispatch,
        DidDispatch
    };

    using EventObserver = Observer<void(Event, const String&)>;
    WTF_EXPORT_PRIVATE void observeEvent(const EventObserver&);
#endif

#if WTF_RUN_LOOP_USES_GENERIC || USE(WINDOWS_EVENT_LOOP)
    // Sets the function the current thread's run loop calls when it has new work: a function was
    // dispatched to it, or a timer was started whose deadline is earlier than every other one. With the
    // generic backend the function may be called from any thread, with no lock held, and must be
    // thread-safe; it must not run the loop itself, only tell the thread that does (see runPendingWork()).
    WTF_EXPORT_PRIVATE static void setWakeUpCallback(WTF::Function<void()>&&);
#endif

#if WTF_RUN_LOOP_USES_GENERIC
    // Host-driven running (Margen).
    //
    // A host that owns the thread's event loop drives the run loop without letting it block or spin:
    // it calls runPendingWork(now) on the run loop's thread, then waits (in its own way) until the
    // deadline returned, or until the wake-up callback above is called, and calls it again. Nothing
    // dispatched to this run loop and no timer on it runs between calls.
    //
    // runPendingWork() fires every timer whose deadline is at or before `now`, then runs the functions
    // dispatched before it was called. Due timers fire by priority as GLib would order them (see
    // TimerBase::setPriority(); all timers have the same priority unless one is set), then earliest
    // deadline first, then in the order they were started. It returns the
    // time the host should call it next: `now` when work is already waiting (a function dispatched while
    // it ran, or a timer already due again), the earliest timer deadline otherwise, or
    // MonotonicTime::infinity() when nothing is scheduled. It runs one pass and never waits.
    WTF_EXPORT_PRIVATE MonotonicTime runPendingWork(MonotonicTime now);

    // The clock timers on this run loop are scheduled against: a timer started with interval `i` gets
    // the deadline currentTime() + i. It is MonotonicTime::now() unless the host installs its own clock,
    // for example a fake clock in tests or a replayed clock in a recording; the host then passes times
    // from that same clock to runPendingWork(). The clock may be called from any thread that starts a
    // timer and must not call back into the run loop.
    WTF_EXPORT_PRIVATE void setClock(Function<MonotonicTime()>&&);
    WTF_EXPORT_PRIVATE MonotonicTime currentTime() const;
#endif

#if USE(WINDOWS_EVENT_LOOP)
    using WindowsMessageHandler = Function<bool(MSG&)>;
    WTF_EXPORT_PRIVATE static void setWindowsMessageHandler(WindowsMessageHandler&&);
    static void registerRunLoopMessageWindowClass();
#endif

    // A RunLoop::Timer is owned by the thread whose run loop it is constructed with: it fires on that
    // run loop's thread, and stop() and the destructor must run on that thread. Stopping or destroying
    // a timer from another thread races with an in-flight callback and is a use-after-free; both assert
    // RunLoop::isCurrent() in debug builds (see assertIsCurrent()). Starting/re-arming a timer from
    // another thread is allowed -- it only schedules onto the run loop and never frees the timer -- which
    // is how RunLoop::dispatch()/dispatchAfter() and cross-thread timer schedulers (e.g. JSRunLoopTimer)
    // work.
    class TimerBase {
        friend class RunLoop;
    public:
        WTF_EXPORT_PRIVATE explicit TimerBase(Ref<RunLoop>&&, ASCIILiteral description);
        // Must run on the run loop's thread if the timer is active (asserted in debug); see class comment.
        WTF_EXPORT_PRIVATE virtual ~TimerBase();

        // May be called from any thread; (re)schedules the timer onto its run loop's thread.
        void startRepeating(Seconds interval) { start(std::max(interval, 0_s), true); }
        void startOneShot(Seconds interval) { start(std::max(interval, 0_s), false); }

        // Must be called on the run loop's thread when the timer is active (asserted in debug).
        WTF_EXPORT_PRIVATE void stop();

        WTF_EXPORT_PRIVATE bool isActive() const;
        WTF_EXPORT_PRIVATE Seconds secondsUntilFire() const;

        virtual void fired() = 0;

#if WTF_RUN_LOOP_USES_GLIB || WTF_RUN_LOOP_USES_GENERIC
        // GLib-style priority (see glib/RunLoopSourcePriority.h): lower values run first. With GLib it
        // is the GSource priority. With the generic backend, among the timers due in one
        // runPendingWork() call, those with lower values fire first; the default is 0.
        WTF_EXPORT_PRIVATE void setPriority(int);
#endif

        ASCIILiteral description() const { return m_description; }

    private:
        WTF_EXPORT_PRIVATE void start(Seconds interval, bool repeat);

        const Ref<RunLoop> m_runLoop;
        ASCIILiteral m_description;

#if USE(WINDOWS_EVENT_LOOP)
        bool isActiveWithLock() const WTF_REQUIRES_LOCK(m_runLoop->m_loopLock);
        void timerFired();
        MonotonicTime m_nextFireDate;
        Seconds m_interval;
        bool m_isRepeating { false };
        bool m_isActive { false };
#elif USE(COCOA_EVENT_LOOP)
        RetainPtr<CFRunLoopTimerRef> m_timer;
#elif WTF_RUN_LOOP_USES_GLIB
        void updateReadyTime();
        GRefPtr<GSource> m_source;
        bool m_isRepeating { false };
        Seconds m_interval { 0 };
#elif WTF_RUN_LOOP_USES_GENERIC
        bool isActiveWithLock() const WTF_REQUIRES_LOCK(m_runLoop->m_loopLock);
        void stopWithLock() WTF_REQUIRES_LOCK(m_runLoop->m_loopLock);

        class ScheduledTask;
        const Ref<ScheduledTask> m_scheduledTask;
#endif
    };

    class Timer : public TimerBase {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(Timer);
    public:
        template <typename TimerFiredClass>
        requires (WTF::HasThreadSafeWeakPtrFunctions<TimerFiredClass>::value)
        Timer(Ref<RunLoop>&& runLoop, ASCIILiteral description, TimerFiredClass* object, void (TimerFiredClass::*function)())
            : Timer(WTF::move(runLoop), description, [weakObject = ThreadSafeWeakPtr { *object }, function] {
                if (RefPtr object = weakObject.get())
                    (object.get()->*function)();
            })
        {
        }

        template <typename TimerFiredClass>
        requires (!WTF::HasThreadSafeWeakPtrFunctions<TimerFiredClass>::value && WTF::HasWeakPtrFunctions<TimerFiredClass>::value && WTF::HasRefPtrMemberFunctions<TimerFiredClass>::value)
        Timer(Ref<RunLoop>&& runLoop, ASCIILiteral description, TimerFiredClass* object, void (TimerFiredClass::*function)())
            : Timer(WTF::move(runLoop), description, [weakObject = WeakPtr { *object }, function] {
                if (RefPtr object = weakObject.get())
                    (object.get()->*function)();
            })
        {
        }

        template <typename TimerFiredClass>
        requires (!WTF::HasThreadSafeWeakPtrFunctions<TimerFiredClass>::value && WTF::HasWeakPtrFunctions<TimerFiredClass>::value && !WTF::HasRefPtrMemberFunctions<TimerFiredClass>::value && WTF::HasCheckedPtrMemberFunctions<TimerFiredClass>::value)
        Timer(Ref<RunLoop>&& runLoop, ASCIILiteral description, TimerFiredClass* object, void (TimerFiredClass::*function)())
            : Timer(WTF::move(runLoop), description, [weakObject = WeakPtr { *object }, function] {
                if (CheckedPtr object = weakObject)
                    (object.get()->*function)();
            })
        {
        }

        template <typename TimerFiredClass>
        requires (!WTF::HasThreadSafeWeakPtrFunctions<TimerFiredClass>::value && !WTF::HasWeakPtrFunctions<TimerFiredClass>::value && WTF::HasCheckedPtrMemberFunctions<TimerFiredClass>::value)
        Timer(Ref<RunLoop>&& runLoop, ASCIILiteral description, TimerFiredClass* object, void (TimerFiredClass::*function)())
            : Timer(WTF::move(runLoop), description, [object = CheckedRef { *object }, function] {
                (object.ptr()->*function)();
            })
        {
        }

        Timer(Ref<RunLoop>&& runLoop, ASCIILiteral description, Function<void ()>&& function)
            : TimerBase(WTF::move(runLoop), description)
            , m_function(WTF::move(function))
        {
        }

#if !PLATFORM(COCOA)
        // FIXME: This constructor isn't as safe as the other ones and should be removed.
        template <typename TimerFiredClass>
        requires (!WTF::HasRefPtrMemberFunctions<TimerFiredClass>::value && !WTF::HasCheckedPtrMemberFunctions<TimerFiredClass>::value)
        Timer(Ref<RunLoop>&& runLoop, ASCIILiteral description, TimerFiredClass* object, void (TimerFiredClass::*function)())
            : Timer(WTF::move(runLoop), description, std::bind(function, object))
        {
            static_assert(IsDeprecatedTimerSmartPointerException<TimerFiredClass>::value, "Classes using RunLoop::Timer should either be RefCounted or CanMakeCheckedPtr");
        }
#endif

    private:
        void fired() override { m_function(); }

        Function<void()> m_function;
    };

    class DispatchTimer final : public TimerBase, public ThreadSafeRefCounted<DispatchTimer> {
        WTF_DEPRECATED_MAKE_FAST_ALLOCATED(DispatchTimer);
    public:
        DispatchTimer(RunLoop& runLoop)
            : TimerBase(runLoop, "DispatchTimer"_s)
        {
        }

        void setFunction(Function<void()>&& function)
        {
            m_function = WTF::move(function);
        }
    private:
        void fired() final { m_function(); }

        Function<void()> m_function;
    };

    WTF_EXPORT_PRIVATE Ref<RunLoop::DispatchTimer> dispatchAfter(Seconds, Function<void()>&&);

    WTF_EXPORT_PRIVATE String listActiveTimersForLogging() const;

private:
    class Holder;
    static ThreadSpecific<Holder, CanBeGCThread::False>& runLoopHolder();

    RunLoop();

    void performWork();

    void registerTimer(TimerBase&);
    void unregisterTimer(TimerBase&);

#if ENABLE(UNFAIR_LOCK)
    mutable UnfairLock m_registeredTimerLock;
#else
    mutable Lock m_registeredTimerLock;
#endif
    HashSet<TimerBase *> m_registeredTimers;

    Deque<Function<void()>> m_currentIteration;

#if ENABLE(UNFAIR_LOCK)
    UnfairLock m_nextIterationLock;
#else
    Lock m_nextIterationLock;
#endif
    Deque<Function<void()>> m_nextIteration WTF_GUARDED_BY_LOCK(m_nextIterationLock);

    bool m_isFunctionDispatchSuspended { false };
    bool m_hasSuspendedFunctions { false };

#if USE(WINDOWS_EVENT_LOOP)
    static LRESULT CALLBACK RunLoopWndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT wndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
    void dispatchMessage(MSG&);
    DWORD msTillNextTimer();
    void fireTimers();
    HWND m_runLoopMessageWindow;
    Deque<TimerBase*> m_timers;

    Lock m_loopLock;
    WindowsMessageHandler m_windowsMessageHandler;
#elif USE(COCOA_EVENT_LOOP)
    static void performWork(void*);
    const RetainPtr<CFRunLoopRef> m_runLoop;
    const RetainPtr<CFRunLoopSourceRef> m_runLoopSource;
#elif WTF_RUN_LOOP_USES_GLIB
    void notifyEvent(Event, const char*);

    void runGLibMainLoop();

    enum class MayBlock { Yes, No };
    void runGLibMainLoopIteration(MayBlock);

    static GSourceFuncs s_runLoopSourceFunctions;
    GRefPtr<GMainContext> m_mainContext;
    GRefPtr<GSource> m_source;

    Lock m_eventObserversLock;
    WeakHashSet<EventObserver> m_eventObservers WTF_GUARDED_BY_LOCK(m_eventObserversLock);

    static constexpr size_t s_pollFDsCapacity = 64;
    Vector<GPollFD, s_pollFDsCapacity> m_pollFDs;

    int m_nestedLoopLevel { 0 };
    std::atomic<bool> m_shouldStop { false };
#elif WTF_RUN_LOOP_USES_GENERIC
    void scheduleWithLock(TimerBase::ScheduledTask&) WTF_REQUIRES_LOCK(m_loopLock);
    void unscheduleWithLock(TimerBase::ScheduledTask&) WTF_REQUIRES_LOCK(m_loopLock);
    void wakeUpWithLock() WTF_REQUIRES_LOCK(m_loopLock);
    // The wake-up callback to call once m_loopLock is released, or null when none is needed: there is
    // none, or the run loop's own thread is inside runPendingWork(), whose result already covers it.
    RefPtr<SharedTask<void()>> wakeUpCallbackToCallWithLock() WTF_REQUIRES_LOCK(m_loopLock);
    bool hasPendingFunctions();

    enum class RunMode {
        Iterate,
        Drain
    };

    enum class Status {
        Clear,
        Stopping,
    };
    void runImpl(RunMode);
    // Tells the activity observers (if the build has them) that the loop did any of `activities`; each
    // observer is called at most once, however many of its activities are in the set.
    void notifyActivities(OptionSet<Activity>);
    bool populateTasks(RunMode, Status&, Vector<Ref<TimerBase::ScheduledTask>>&);
    // Removes the timers due at `now` from m_schedules, in the order they fire.
    Vector<Ref<TimerBase::ScheduledTask>> takeDueTimersWithLock(MonotonicTime now) WTF_REQUIRES_LOCK(m_loopLock);
    void fireTimers(Vector<Ref<TimerBase::ScheduledTask>>&&);

    friend class TimerBase;

    Lock m_loopLock;
    Condition m_readyToRun;
    Condition m_stopCondition;
    RedBlackTree<TimerBase::ScheduledTask, MonotonicTime> m_schedules;
    Vector<Status*> m_mainLoops;
    bool m_shutdown { false };
    bool m_pendingTasks { false };

    // Shared so that it can be called after m_loopLock is released while the host replaces it.
    RefPtr<SharedTask<void()>> m_wakeUpCallback WTF_GUARDED_BY_LOCK(m_loopLock);
    // How deep the run loop's own thread is in runPendingWork(); only read and written on that thread.
    unsigned m_runPendingWorkDepth { 0 };

    mutable Lock m_clockLock;
    Function<MonotonicTime()> m_clock WTF_GUARDED_BY_LOCK(m_clockLock);
#endif

#if WTF_RUN_LOOP_HAS_ACTIVITY_OBSERVERS
    friend class ActivityObserver;
    WTF_EXPORT_PRIVATE void observeActivity(const Ref<ActivityObserver>&);
    WTF_EXPORT_PRIVATE void unobserveActivity(const Ref<ActivityObserver>&);
    void notifyActivity(Activity);

    using ActivityObservers = Vector<Ref<ActivityObserver>, 4>;
    Lock m_activityObserversLock;
    ActivityObservers m_activityObservers WTF_GUARDED_BY_LOCK(m_activityObserversLock);
    OptionCountedSet<Activity> m_activities WTF_GUARDED_BY_LOCK(m_activityObserversLock);
#endif

#if USE(WINDOWS_EVENT_LOOP)
    Function<void()> m_wakeUpCallback;
#endif
};

inline void assertIsCurrent(const RunLoop& runLoop) WTF_ASSERTS_ACQUIRED_CAPABILITY(runLoop)
{
    UNUSED_PARAM(runLoop);
    ASSERT_WITH_SECURITY_IMPLICATION(runLoop.isCurrent());
}

// Like assertIsCurrent(), but enforced in release builds too. Used by RunLoop::Timer::stop() and the
// destructor, where running off the run loop's thread while the timer is active is a cross-thread
// use-after-free, so it must crash even when debug assertions are disabled.
inline void releaseAssertIsCurrent(const RunLoop& runLoop) WTF_ASSERTS_ACQUIRED_CAPABILITY(runLoop)
{
    RELEASE_ASSERT(runLoop.isCurrent());
}

} // namespace WTF

using WTF::RunLoop;
using WTF::RunLoopMode;
using WTF::assertIsCurrent;
using WTF::releaseAssertIsCurrent;
