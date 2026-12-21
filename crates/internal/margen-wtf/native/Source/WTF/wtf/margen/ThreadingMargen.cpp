/*
 * Copyright (C) 2007, 2009, 2015 Apple Inc. All rights reserved.
 * Copyright (C) 2007 Justin Haygood <jhaygood@reaktix.com>
 * Copyright (C) 2011 Research In Motion Limited. All rights reserved.
 * Copyright (C) 2017 Yusuke Suzuki <utatane.tea@gmail.com>
 * Copyright (C) 2026 Igalia S.L.
 * Copyright (C) 2026 Margen contributors
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 * 3.  Neither the name of Apple Inc. ("Apple") nor the names of
 *     its contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE AND ITS CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// WTF's threads, thread-local storage, locks and conditions on margen-platform (margen/platform.h): the program's
// host gives them, not the operating system. Adapted from posix/ThreadingPOSIX.cpp, which the integrated CMake
// build still uses. What the operating system did there and the platform interface does not offer is left out:
// thread names, scheduling priorities and policies, and suspending another thread (only JavaScriptCore's garbage
// collector and sampling profiler did that). docs/DECISIONS.md, 2026-12-21: "WTF on margen-platform".

#include "config.h"
#include <wtf/Threading.h>

#if USE(MARGEN_PLATFORM)

#include <limits>
#include <wtf/Logging.h>
#include <wtf/StdLibExtras.h>
#include <wtf/ThreadingPrimitives.h>
#include <wtf/WallTime.h>

namespace WTF {

Thread::~Thread() = default;

void Thread::initializePlatformThreading()
{
    // Nothing to set up: there is no suspend signal to install.
}

ThreadIdentifier Thread::currentID()
{
    return margen_platform_thread_current_id();
}

void Thread::initializeCurrentThreadEvenIfNonWTFCreated()
{
}

static void wtfThreadEntryPoint(void* context)
{
    Thread::entryPoint(static_cast<Thread::NewThreadContext*>(context));
}

bool Thread::establishHandle(NewThreadContext& context, StackAllocationSpecification stackSpec, QOS, SchedulingPolicy)
{
    size_t stackSize = 0;
    switch (stackSpec.kind()) {
    case StackAllocationSpecification::Kind::Default:
        break;
    case StackAllocationSpecification::Kind::SizeOnly:
        stackSize = stackSpec.sizeBytes();
        break;
    case StackAllocationSpecification::Kind::SizeAndLocation:
        // The host allocates its threads' stacks; a stack supplied by the caller cannot be handed over.
        LOG_ERROR("A thread with a caller-supplied stack cannot be started on margen-platform");
        return false;
    }

    PlatformThreadHandle handle = 0;
    if (!margen_platform_thread_spawn(wtfThreadEntryPoint, &context, stackSize, &handle)) {
        LOG_ERROR("The platform host could not start a thread (it may have no threads)");
        return false;
    }
    establishPlatformSpecificHandle(handle);
    return true;
}

void Thread::updateSchedulingAttributes(SchedulingState) const
{
    // The platform interface has no scheduling attributes.
}

void Thread::initializeSchedulingAttributes()
{
    updateSchedulingAttributes(SchedulingState::Full);
}

void Thread::initializeCurrentThreadInternal(const char*)
{
    // The platform interface has no thread names.
    initializeCurrentThreadEvenIfNonWTFCreated();
}

void Thread::changePriority(int)
{
}

int Thread::waitForCompletion()
{
    PlatformThreadHandle handle;
    {
        Locker locker { m_mutex };
        handle = m_handle;
    }

    bool joined = margen_platform_thread_join(handle);
    if (!joined)
        LOG_ERROR("Thread %p was unable to be joined.\n", this);

    Locker locker { m_mutex };
    ASSERT(joinableState() == Joinable);

    // If the thread has already exited, then do nothing. If the thread hasn't exited yet, then just signal that we've already joined on it.
    // In both cases, Thread::destructTLS() will take care of destroying Thread.
    if (!hasExited())
        didJoin();

    return joined ? 0 : 1;
}

void Thread::detach()
{
    Locker locker { m_mutex };
    margen_platform_thread_detach(m_handle);
    if (!hasExited())
        didBecomeDetached();
}

Thread& Thread::initializeCurrentTLS()
{
    // Not a WTF-created thread, Thread is not established yet.
    WTF::initialize();
    Ref thread = adoptRef(*new Thread(defaultQOS, SchedulingPolicy::Other));
    // A thread the host did not start has no handle; it cannot be joined or detached through WTF.
    thread->establishPlatformSpecificHandle(0);
    thread->initializeInThread();
    initializeCurrentThreadEvenIfNonWTFCreated();

    return initializeTLS(WTF::move(thread));
}

auto Thread::suspend(const ThreadSuspendLocker&) -> Expected<void, PlatformSuspendError>
{
    RELEASE_ASSERT_WITH_MESSAGE(this != &Thread::currentSingleton(), "We do not support suspending the current thread itself.");
    return makeUnexpected(1);
}

void Thread::resume(const ThreadSuspendLocker&)
{
    // suspend() never succeeds, so there is nothing to resume.
    RELEASE_ASSERT_NOT_REACHED();
}

size_t Thread::getRegisters(const ThreadSuspendLocker&, PlatformRegisters&)
{
    // Registers can be read only from a suspended thread, and suspend() never succeeds.
    RELEASE_ASSERT_NOT_REACHED();
    return 0;
}

void Thread::establishPlatformSpecificHandle(PlatformThreadHandle handle)
{
    Locker locker { m_mutex };
    m_handle = handle;
}

#if !HAVE(FAST_TLS)
void Thread::initializeTLSKey()
{
    threadSpecificKeyCreate(&s_key, destructTLS);
}
#endif

Thread& Thread::initializeTLS(Ref<Thread>&& thread)
{
    // We leak the ref to keep the Thread alive while it is held in TLS. destructTLS will deref it later at thread destruction time.
    SUPPRESS_UNCOUNTED_LOCAL auto& threadInTLS = thread.leakRef();
    ASSERT(s_key != InvalidThreadSpecificKey);
    threadSpecificSet(s_key, &threadInTLS);
    return threadInTLS;
}

void Thread::destructTLS(void* data)
{
    Thread* thread = static_cast<Thread*>(data);
    ASSERT(thread);

    if (thread->m_isDestroyedOnce) {
        thread->didExit();
        thread->deref();
        return;
    }

    thread->m_isDestroyedOnce = true;
    // Re-setting the value for key causes another destructTLS() call after all other thread-specific destructors were
    // called (margen-platform runs the destructors again for values stored during a round, as pthreads do).
    ASSERT(s_key != InvalidThreadSpecificKey);
    threadSpecificSet(s_key, thread);

    // Destructor of ClientData can rely on Thread::currentSingleton() (e.g. AtomStringTable).
    // We destroy it after re-setting Thread::currentSingleton() so that we can ensure destruction
    // can still access to it.
    thread->m_clientData = nullptr;
}

// The host's lock or condition, created the first time it is needed. Two threads may race to create it: the loser
// frees its own and uses the winner's.
template<typename Object>
static Object* lazilyCreated(std::atomic<Object*>& slot, Object* (*create)(), void (*destroy)(Object*))
{
    Object* object = slot.load(std::memory_order_acquire);
    if (object) [[likely]]
        return object;
    Object* created = create();
    RELEASE_ASSERT(created);
    if (slot.compare_exchange_strong(object, created, std::memory_order_acq_rel, std::memory_order_acquire))
        return created;
    destroy(created);
    return object;
}

MargenMutex* Mutex::platformMutex()
{
    return lazilyCreated(m_mutex, margen_platform_mutex_new, margen_platform_mutex_free);
}

Mutex::~Mutex()
{
    if (MargenMutex* mutex = m_mutex.load(std::memory_order_acquire))
        margen_platform_mutex_free(mutex);
}

void Mutex::lock()
{
    margen_platform_mutex_lock(platformMutex());
}

bool Mutex::tryLock()
{
    return margen_platform_mutex_try_lock(platformMutex());
}

void Mutex::unlock()
{
    margen_platform_mutex_unlock(platformMutex());
}

MargenCondvar* ThreadCondition::platformCondition()
{
    return lazilyCreated(m_condition, margen_platform_condvar_new, margen_platform_condvar_free);
}

ThreadCondition::~ThreadCondition()
{
    if (MargenCondvar* condition = m_condition.load(std::memory_order_acquire))
        margen_platform_condvar_free(condition);
}

void ThreadCondition::wait(Mutex& mutex)
{
    margen_platform_condvar_wait(platformCondition(), mutex.platformMutex(), MARGEN_PLATFORM_NO_TIMEOUT);
}

bool ThreadCondition::timedWait(Mutex& mutex, WallTime absoluteTime)
{
    if (absoluteTime.isInfinity()) {
        if (absoluteTime == -WallTime::infinity())
            return false;
        wait(mutex);
        return true;
    }

    // The platform waits for a duration; the wall clock only says how long that is from now.
    Seconds remaining = absoluteTime - WallTime::now();
    if (remaining <= 0_s)
        return false;
    double nanoseconds = remaining.nanoseconds();
    if (nanoseconds >= static_cast<double>(std::numeric_limits<uint64_t>::max() - 1)) {
        wait(mutex);
        return true;
    }
    return margen_platform_condvar_wait(platformCondition(), mutex.platformMutex(), static_cast<uint64_t>(nanoseconds));
}

void ThreadCondition::signal()
{
    margen_platform_condvar_notify_one(platformCondition());
}

void ThreadCondition::broadcast()
{
    margen_platform_condvar_notify_all(platformCondition());
}

void Thread::yield()
{
    margen_platform_thread_yield();
}

} // namespace WTF

#endif // USE(MARGEN_PLATFORM)
