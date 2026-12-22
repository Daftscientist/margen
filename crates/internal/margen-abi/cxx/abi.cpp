// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The runtime behind margen/abi.h: version, strings, errors, the document thread and the release queue.
#include "config.h"
#include <margen/abi_glue.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <wtf/HashMap.h>
#include <wtf/Lock.h>
#include <wtf/MainThread.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/text/CString.h>

// Every function defined here is declared in margen/abi.h or margen/abi_glue.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

namespace margen::abi {

// ---- Test support -------------------------------------------------------------------------------------------

std::atomic<bool> testingEnabled { false };

namespace {

std::atomic<int32_t> liveStrings { 0 };
std::atomic<int32_t> wrongThreadCalls { 0 };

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
};

thread_local LastError lastError;

void record(margen_status status, std::span<const char8_t> message)
{
    ASSERT(status != MARGEN_OK);
    lastError.status = status;
    lastError.message.assign(reinterpret_cast<const char*>(message.data()), message.size());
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
    WTF::initializeMainThread();
    return WTF::isMainThread();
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

size_t margen_drain_release_queue(void)
{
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

} // extern "C"
