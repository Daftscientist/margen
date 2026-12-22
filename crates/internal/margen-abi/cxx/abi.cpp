// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The runtime behind margen/abi.h: version, strings, errors, the document thread and the release queue.
#include "config.h"
#include <margen/abi_glue.h>

#include "engine_link.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>
#include <wtf/HashMap.h>
#include <wtf/Condition.h>
#include <wtf/Lock.h>
#include <wtf/MainThread.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/ThreadSafeRefCounted.h>
#include <wtf/Vector.h>
#include <wtf/text/CString.h>

// Every function defined here is declared in margen/abi.h or margen/abi_glue.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

namespace margen::abi {

// ---- Test support -------------------------------------------------------------------------------------------

std::atomic<bool> testingEnabled { false };

namespace {

std::atomic<int32_t> liveStrings { 0 };
std::atomic<int32_t> wrongThreadCalls { 0 };
std::atomic<int32_t> handedOverCalls { 0 };
std::atomic<int32_t> callbacksOnCaller { 0 };

// The objects functions returned while counting, by address, with a test of whether each is still alive (a weak
// pointer). An address that comes back for a new object replaces the entry of the old one.
WTF::Lock trackedLock;
WTF::HashMap<const void*, WTF::Function<bool()>>& tracked() WTF_REQUIRES_LOCK(trackedLock)
{
    static WTF::NeverDestroyed<WTF::HashMap<const void*, WTF::Function<bool()>>> objects;
    return objects.get();
}

void countString(int32_t change)
{
    if (testing())
        liveStrings.fetch_add(change, std::memory_order_relaxed);
}

} // namespace

void countWrongThreadCall()
{
    wrongThreadCalls.fetch_add(1, std::memory_order_relaxed);
}

void trackObject(const void* key, WTF::Function<bool()>&& alive)
{
    if (!testing())
        return;
    WTF::Locker locker { trackedLock };
    tracked().set(key, WTF::move(alive));
}

// ---- Strings ------------------------------------------------------------------------------------------------

static std::span<const char8_t> bytes(margen_str string)
{
    ASSERT(string.data || !string.len);
    return { reinterpret_cast<const char8_t*>(string.data), string.len };
}

WTF::String toString(margen_str string)
{
    if (!string.data)
        return { };
    // Returns the empty (not null) string for zero bytes and replaces invalid sequences with U+FFFD.
    return WTF::String::fromUTF8ReplacingInvalidSequences(bytes(string));
}

WTF::AtomString toAtomString(margen_str string)
{
    return WTF::AtomString { toString(string) };
}

WTF::Vector<WTF::String> toStringVector(margen_str_slice slice)
{
    ASSERT(slice.items || !slice.len);
    WTF::Vector<WTF::String> result;
    if (!slice.items)
        return result;
    result.reserveInitialCapacity(slice.len);
    for (size_t i = 0; i < slice.len; ++i)
        result.append(toString(slice.items[i]));
    return result;
}

// malloc, crashing on failure like WebKit's own allocator. Owned strings and arrays are malloc'd so that
// margen_string_free can be a plain free() whichever crate produced them.
static void* allocate(size_t size)
{
    void* memory = std::malloc(size ? size : 1);
    if (!memory)
        CRASH();
    return memory;
}

margen_string toOwned(std::span<const char8_t> utf8)
{
    auto* data = static_cast<char*>(allocate(utf8.size() + 1));
    if (!utf8.empty())
        std::memcpy(data, utf8.data(), utf8.size());
    data[utf8.size()] = 0;
    countString(1);
    return { data, utf8.size() };
}

margen_string toOwned(const WTF::String& string)
{
    if (string.isNull())
        return { nullptr, 0 };
    auto utf8 = string.utf8(WTF::StrictConversionReplacingUnpairedSurrogatesWithFFFD);
    auto span = utf8.span();
    return margen::abi::toOwned(std::span<const char8_t> { reinterpret_cast<const char8_t*>(span.data()), span.size() });
}

margen_string_array toOwnedArray(std::span<const WTF::String> strings)
{
    if (strings.empty())
        return { nullptr, 0 };
    auto* items = static_cast<margen_string*>(allocate(strings.size() * sizeof(margen_string)));
    for (size_t i = 0; i < strings.size(); ++i)
        items[i] = toOwned(strings[i]);
    return { items, strings.size() };
}

// ---- Errors -------------------------------------------------------------------------------------------------

namespace {

struct StatusName {
    margen_status status;
    const char* name;
};

// Every status this library knows, with the name JavaScript would show for it.
constexpr StatusName statusNames[] = {
    { MARGEN_INDEX_SIZE_ERR, "IndexSizeError" },
    { MARGEN_HIERARCHY_REQUEST_ERR, "HierarchyRequestError" },
    { MARGEN_WRONG_DOCUMENT_ERR, "WrongDocumentError" },
    { MARGEN_INVALID_CHARACTER_ERR, "InvalidCharacterError" },
    { MARGEN_NO_MODIFICATION_ALLOWED_ERR, "NoModificationAllowedError" },
    { MARGEN_NOT_FOUND_ERR, "NotFoundError" },
    { MARGEN_NOT_SUPPORTED_ERR, "NotSupportedError" },
    { MARGEN_INUSE_ATTRIBUTE_ERR, "InUseAttributeError" },
    { MARGEN_INVALID_STATE_ERR, "InvalidStateError" },
    { MARGEN_SYNTAX_ERR, "SyntaxError" },
    { MARGEN_INVALID_MODIFICATION_ERR, "InvalidModificationError" },
    { MARGEN_NAMESPACE_ERR, "NamespaceError" },
    { MARGEN_INVALID_ACCESS_ERR, "InvalidAccessError" },
    { MARGEN_TYPE_MISMATCH_ERR, "TypeMismatchError" },
    { MARGEN_SECURITY_ERR, "SecurityError" },
    { MARGEN_NETWORK_ERR, "NetworkError" },
    { MARGEN_ABORT_ERR, "AbortError" },
    { MARGEN_URL_MISMATCH_ERR, "URLMismatchError" },
    { MARGEN_QUOTA_EXCEEDED_ERR, "QuotaExceededError" },
    { MARGEN_TIMEOUT_ERR, "TimeoutError" },
    { MARGEN_INVALID_NODE_TYPE_ERR, "InvalidNodeTypeError" },
    { MARGEN_DATA_CLONE_ERR, "DataCloneError" },
    { MARGEN_ENCODING_ERROR, "EncodingError" },
    { MARGEN_NOT_READABLE_ERROR, "NotReadableError" },
    { MARGEN_UNKNOWN_ERROR, "UnknownError" },
    { MARGEN_CONSTRAINT_ERROR, "ConstraintError" },
    { MARGEN_DATA_ERROR, "DataError" },
    { MARGEN_TRANSACTION_INACTIVE_ERROR, "TransactionInactiveError" },
    { MARGEN_READONLY_ERROR, "ReadonlyError" },
    { MARGEN_VERSION_ERROR, "VersionError" },
    { MARGEN_OPERATION_ERROR, "OperationError" },
    { MARGEN_NOT_ALLOWED_ERROR, "NotAllowedError" },
    { MARGEN_TYPE_ERROR, "TypeError" },
    { MARGEN_RANGE_ERROR, "RangeError" },
    { MARGEN_OUT_OF_MEMORY_ERROR, "OutOfMemoryError" },
};

// The last failure on this thread. The message is kept as UTF-8 so reading it back is a copy.
struct LastError {
    margen_status status { MARGEN_OK };
    std::string message;
    // Counts the failures recorded on this thread, so a hand-over can tell whether the call it ran failed.
    uint64_t serial { 0 };
};

thread_local LastError lastError;

void record(margen_status status, std::span<const char8_t> message)
{
    ASSERT(status != MARGEN_OK);
    lastError.status = status;
    lastError.message.assign(reinterpret_cast<const char*>(message.data()), message.size());
    ++lastError.serial;
}

} // namespace

margen_status setLastError(margen_status status, const WTF::String& message)
{
    auto utf8 = message.utf8(WTF::StrictConversionReplacingUnpairedSurrogatesWithFFFD);
    auto span = utf8.span();
    record(status, { reinterpret_cast<const char8_t*>(span.data()), span.size() });
    return status;
}

// ---- Release queue ------------------------------------------------------------------------------------------

namespace {

struct PendingRelease {
    void* handle;
    margen_release_fn release;
};

WTF::Lock releaseQueueLock;
WTF::Vector<PendingRelease>& releaseQueue() WTF_REQUIRES_LOCK(releaseQueueLock)
{
    static WTF::NeverDestroyed<WTF::Vector<PendingRelease>> queue;
    return queue.get();
}

} // namespace

// ---- Calls from other threads -------------------------------------------------------------------------------
//
// A call from a thread that is not the document thread becomes a piece of Work that the document thread runs while the
// caller waits (see "Threads" in margen/abi.h). The two threads share a Session for the length of the call and talk
// through it: the caller waits for its Work to finish, and runs the callbacks the engine sends it meanwhile; the
// engine, when it has a callback for the caller, waits for that to finish, and runs the calls the caller makes from
// inside it. So a callback may call the engine again without either side blocking the other.

namespace {

struct Work {
    JobFunction function;
    void* context;
    // For work the document thread runs: a job given to margen_run_on_document_thread, whose callbacks run on the
    // document thread like the job itself, and not on the thread waiting for it.
    bool direct { false };
    // Whether the work has run. Set under the session's lock; the waiting thread may also read it without, while it spins.
    std::atomic<bool> finished { false };
    // What the thread that ran the work recorded, for the thread that asked for it.
    bool failed { false };
    margen_status status { MARGEN_OK };
    std::string message;
    size_t stringLength { 0 };
};

class Session : public WTF::ThreadSafeRefCounted<Session> {
public:
    static WTF::Ref<Session> create() { return WTF::adoptRef(*new Session); }

    WTF::Lock lock;
    WTF::Condition changed;
    // Calls the caller makes from inside a callback, for the document thread; guarded by lock.
    WTF::Vector<Work*> forEngine;
    // Callbacks for the caller's thread, from the document thread; guarded by lock.
    WTF::Vector<Work*> forCaller;

private:
    Session() = default;
};

// On a thread that is not the document thread: the session of the call this thread is waiting in.
thread_local Session* callerSession = nullptr;
// On the document thread: the session of the call it is running for another thread, if it runs one.
thread_local Session* engineSession = nullptr;

// How long a waiting thread looks for the work to finish before it sleeps (each round is a few nanoseconds).
constexpr int spinLimit = 2000;

inline void cpuRelax()
{
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    asm volatile("yield");
#endif
}

// Run the work on this thread, and note what it recorded.
void runWork(Work& work)
{
    auto serial = lastError.serial;
    work.function(work.context);
    if (lastError.serial != serial) {
        work.failed = true;
        work.status = lastError.status;
        work.message = lastError.message;
    }
    work.stringLength = lastStringLength;
}

// Run, on the document thread, work that the thread waiting in `session` asked for. The callbacks it causes go back to
// that thread, unless the work is a job of margen_run_on_document_thread.
void runForCaller(Session& session, Work& work)
{
    Session* previous = std::exchange(engineSession, work.direct ? nullptr : &session);
    runWork(work);
    engineSession = previous;
}

// Give the waiting thread what the work recorded.
void takeResult(Work& work)
{
    if (work.failed) {
        lastError.status = work.status;
        lastError.message = std::move(work.message);
        ++lastError.serial;
    }
    lastStringLength = work.stringLength;
}

// Wait until `work` has finished, running the items `queue` gets meanwhile on this thread. The queue is the session's
// `forCaller` on the caller's thread (callbacks) and its `forEngine` on the document thread (nested calls).
void waitFor(Session& session, Work& work, WTF::Vector<Work*> Session::* queue, bool runForEngine)
{
    // A call that takes a few microseconds is over before a sleeping thread has been woken, so look a little first.
    for (int spin = 0; spin < spinLimit && !work.finished.load(std::memory_order_acquire); ++spin) {
        if (spin > spinLimit / 4)
            cpuRelax();
    }
    session.lock.lock();
    while (!work.finished) {
        auto& items = session.*queue;
        if (!items.isEmpty()) {
            Work* item = items[0];
            items.removeAt(0);
            session.lock.unlock();
            if (runForEngine)
                runForCaller(session, *item);
            else
                item->function(item->context);
            session.lock.lock();
            item->finished = true;
            session.changed.notifyAll();
            continue;
        }
        session.changed.wait(session.lock);
    }
    session.lock.unlock();
}

// What the document thread runs for a call handed over: the call's work, with the session known to callbacks.
struct Launch {
    WTF::Ref<Session> session;
    Work* work;
};

// Calls on their way to the document thread; the engine thread stays awake a moment after a call while there are none.
std::atomic<int> incomingLaunches { 0 };

void runLaunch(void* pointer)
{
    incomingLaunches.fetch_sub(1, std::memory_order_relaxed);
    auto* launch = static_cast<Launch*>(pointer);
    WTF::Ref<Session> session = WTF::move(launch->session);
    Work* work = launch->work;
    delete launch;
    runForCaller(session.get(), *work);
    // The caller owns the work and may return as soon as it sees it finished: it is not touched after this. The session
    // is kept alive by the reference taken above.
    session->lock.lock();
    work->finished.store(true, std::memory_order_release);
    session->changed.notifyAll();
    session->lock.unlock();
    // The next call from a busy caller usually comes within microseconds: stay awake for it, as the callers do.
    for (int spin = 0; spin < spinLimit * 2 && !incomingLaunches.load(std::memory_order_relaxed); ++spin) {
        if (spin > spinLimit)
            cpuRelax();
    }
}

bool runWhileEngineWaits(JobFunction, void*);

bool handOver(JobFunction function, void* context, bool direct)
{
    if (testing())
        handedOverCalls.fetch_add(1, std::memory_order_relaxed);
    // Rust code reaches the engine through margen-wtf's queue, which the document thread is not reading while it waits
    // for one of this thread's callbacks. Say how to reach it then; no callback can be delivered before this.
    static const bool routed = (margen_abi_set_waiting_route(runWhileEngineWaits), true);
    static_cast<void>(routed);
    Work work { function, context, direct };
    if (Session* session = callerSession) {
        // Called from inside a callback this thread is running for the document thread: it is waiting for us, so the
        // call goes to it directly.
        session->lock.lock();
        session->forEngine.append(&work);
        session->changed.notifyAll();
        session->lock.unlock();
        waitFor(*session, work, &Session::forCaller, false);
        takeResult(work);
        return true;
    }
    auto session = Session::create();
    auto* launch = new Launch { session.copyRef(), &work };
    callerSession = session.ptr();
    incomingLaunches.fetch_add(1, std::memory_order_relaxed);
    if (!margen_abi_post_to_engine_thread(runLaunch, launch)) {
        incomingLaunches.fetch_sub(1, std::memory_order_relaxed);
        callerSession = nullptr;
        delete launch;
        setLastError(MARGEN_INVALID_STATE_ERR, WTF::String::fromLatin1("the engine cannot run this call: the document thread belongs to another thread of the program, which must make all calls itself"));
        return false;
    }
    waitFor(session.get(), work, &Session::forCaller, false);
    callerSession = nullptr;
    takeResult(work);
    return true;
}

// Run function(context) on the document thread if it is waiting for this one, which is then running a callback for it.
// False, running nothing, if it is not.
bool runWhileEngineWaits(JobFunction function, void* context)
{
    return callerSession && handOver(function, context, false);
}

} // namespace

bool runOnDocumentThread(JobFunction function, void* context)
{
    if (WTF::isMainThread()) {
        function(context);
        return true;
    }
    return handOver(function, context, false);
}

bool runOnWaitingThread(JobFunction function, void* context)
{
    Session* session = engineSession;
    if (!session)
        return false;
    if (testing())
        callbacksOnCaller.fetch_add(1, std::memory_order_relaxed);
    Work work { function, context };
    session->lock.lock();
    session->forCaller.append(&work);
    session->changed.notifyAll();
    session->lock.unlock();
    waitFor(*session, work, &Session::forEngine, true);
    return true;
}

} // namespace margen::abi

using namespace margen::abi;

extern "C" {

uint32_t margen_abi_version(void)
{
    return MARGEN_ABI_VERSION;
}

void margen_string_free(margen_string string)
{
    if (string.data)
        countString(-1);
    std::free(string.data);
}

void margen_string_copy_and_free(margen_string string, char* destination)
{
    if (string.data && string.len && destination)
        std::memcpy(destination, string.data, string.len);
    margen_string_free(string);
}

void margen_string_array_free(margen_string_array array)
{
    for (size_t i = 0; i < array.len; ++i)
        margen_string_free(array.items[i]);
    std::free(array.items);
}

const char* margen_status_name(margen_status status)
{
    for (auto& entry : statusNames) {
        if (entry.status == status)
            return entry.name;
    }
    return nullptr;
}

margen_status margen_status_from_name(margen_str name)
{
    auto wanted = bytes(name);
    for (auto& entry : statusNames) {
        size_t length = std::strlen(entry.name);
        if (length == wanted.size() && !std::memcmp(entry.name, wanted.data(), length))
            return entry.status;
    }
    return MARGEN_UNKNOWN_ERROR;
}

margen_status margen_last_error_code(void)
{
    return lastError.status;
}

margen_string margen_last_error_name(void)
{
    if (lastError.status == MARGEN_OK)
        return { nullptr, 0 };
    // A status this library does not know (from a newer crate) still gets a name.
    const char* name = margen_status_name(lastError.status);
    if (!name)
        name = "Error";
    return margen::abi::toOwned(std::span<const char8_t> { reinterpret_cast<const char8_t*>(name), std::strlen(name) });
}

margen_string margen_last_error_message(void)
{
    if (lastError.status == MARGEN_OK)
        return { nullptr, 0 };
    auto& message = lastError.message;
    return margen::abi::toOwned(std::span<const char8_t> { reinterpret_cast<const char8_t*>(message.data()), message.size() });
}

margen_status margen_set_last_error(margen_status status, margen_str message)
{
    ASSERT(status != MARGEN_OK);
    return margen::abi::setLastError(status, margen::abi::toString(message));
}

bool margen_init_document_thread(void)
{
    return margen_abi_adopt_engine_thread();
}

bool margen_is_document_thread(void)
{
    return WTF::isMainThread();
}

void margen_release_later(void* handle, margen_release_fn release)
{
    ASSERT(release);
    if (!handle)
        return;
    WTF::Locker locker { releaseQueueLock };
    releaseQueue().append({ handle, release });
}

bool margen_run_on_document_thread(margen_job_fn job, void* context)
{
    ASSERT(job);
    if (WTF::isMainThread()) {
        job(context);
        return true;
    }
    return margen::abi::handOver(job, context, true);
}

bool margen_post_to_document_thread(margen_job_fn job, void* context)
{
    ASSERT(job);
    return margen_abi_post_to_engine_thread(job, context);
}

size_t margen_drain_release_queue(void)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_drain_release_queue);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    size_t count = 0;
    // Releasing can destroy objects whose user data is freed by a language that queues further releases, so
    // drain until the queue stays empty. The lock is never held while a release runs.
    while (true) {
        WTF::Vector<PendingRelease> batch;
        {
            WTF::Locker locker { releaseQueueLock };
            batch = std::exchange(releaseQueue(), { });
        }
        if (batch.isEmpty())
            return count;
        for (auto& pending : batch)
            pending.release(pending.handle);
        count += batch.size();
    }
}

void margen_testing_enable(void)
{
    testingEnabled.store(true, std::memory_order_relaxed);
}

int32_t margen_testing_live_objects(void)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_testing_live_objects);
    MARGEN_ASSERT_DOCUMENT_THREAD();
    WTF::Locker locker { trackedLock };
    tracked().removeIf([](auto& entry) { return !entry.value(); });
    return static_cast<int32_t>(tracked().size());
}

int32_t margen_testing_live_strings(void)
{
    return liveStrings.load(std::memory_order_relaxed);
}

int32_t margen_testing_pending_releases(void)
{
    WTF::Locker locker { releaseQueueLock };
    return static_cast<int32_t>(releaseQueue().size());
}

int32_t margen_testing_wrong_thread_calls(void)
{
    return wrongThreadCalls.load(std::memory_order_relaxed);
}

int32_t margen_testing_handed_over_calls(void)
{
    return handedOverCalls.load(std::memory_order_relaxed);
}

int32_t margen_testing_callbacks_on_caller(void)
{
    return callbacksOnCaller.load(std::memory_order_relaxed);
}

} // extern "C"
