/*
 * Margen web API C ABI: the shared runtime (status and last error, strings, arrays, deferred release).
 *
 * Part of the margen-bindgen output; copied unchanged into every generated tree. Built once, by the crate that exports
 * the `dom` group (docs/BINDINGS.md, section 17).
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "config.h"
#include "MargenGlue.h"

#include "DOMException.h"
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <wtf/Lock.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/Vector.h>

namespace margen::glue {

namespace {

struct LastError {
    margen_status code { MARGEN_OK };
    WTF::String name;
    WTF::String message;
};

LastError& lastError()
{
    static thread_local LastError error;
    return error;
}

} // namespace

margen_status setLastError(margen_status code, const WTF::String& name, const WTF::String& message)
{
    auto& error = lastError();
    error.code = code;
    error.name = name.isolatedCopy();
    error.message = message.isolatedCopy();
    return code;
}

static margen_status statusForCode(WebCore::ExceptionCode code)
{
    using WebCore::ExceptionCode;
    switch (code) {
    case ExceptionCode::RangeError:
        return MARGEN_RANGE_ERROR;
    case ExceptionCode::TypeError:
        return MARGEN_TYPE_ERROR;
    case ExceptionCode::StackOverflowError:
    case ExceptionCode::OutOfMemoryError:
        return MARGEN_OUT_OF_MEMORY_ERROR;
    case ExceptionCode::ExistingExceptionError:
        return MARGEN_UNKNOWN_ERROR;
    case ExceptionCode::EncodingError:
        return MARGEN_ENCODING_ERROR;
    case ExceptionCode::NotReadableError:
        return MARGEN_NOT_READABLE_ERROR;
    case ExceptionCode::UnknownError:
        return MARGEN_UNKNOWN_ERROR;
    case ExceptionCode::ConstraintError:
        return MARGEN_CONSTRAINT_ERROR;
    case ExceptionCode::DataError:
        return MARGEN_DATA_ERROR;
    case ExceptionCode::TransactionInactiveError:
        return MARGEN_TRANSACTION_INACTIVE_ERROR;
    case ExceptionCode::ReadonlyError:
        return MARGEN_READONLY_ERROR;
    case ExceptionCode::VersionError:
        return MARGEN_VERSION_ERROR;
    case ExceptionCode::OperationError:
        return MARGEN_OPERATION_ERROR;
    case ExceptionCode::NotAllowedError:
        return MARGEN_NOT_ALLOWED_ERROR;
    default:
        break;
    }
    auto legacy = WebCore::DOMException::description(code).legacyCode;
    return legacy ? static_cast<margen_status>(legacy) : MARGEN_UNKNOWN_ERROR;
}

margen_status fromException(const WebCore::Exception& exception)
{
    auto code = exception.code();
    WTF::String name;
    switch (code) {
    case WebCore::ExceptionCode::RangeError:
        name = "RangeError"_s;
        break;
    case WebCore::ExceptionCode::TypeError:
        name = "TypeError"_s;
        break;
    case WebCore::ExceptionCode::StackOverflowError:
    case WebCore::ExceptionCode::OutOfMemoryError:
        name = "OutOfMemoryError"_s;
        break;
    case WebCore::ExceptionCode::ExistingExceptionError:
        name = "UnknownError"_s;
        break;
    default:
        name = WebCore::DOMException::name(code);
        break;
    }
    WTF::String message = exception.message();
    if (message.isEmpty() && code != WebCore::ExceptionCode::ExistingExceptionError)
        message = WebCore::DOMException::message(code);
    return setLastError(statusForCode(code), name, message);
}

margen_string allocString(std::span<const char> bytes)
{
    auto* data = static_cast<char*>(std::malloc(bytes.size() + 1));
    if (!data)
        return { nullptr, 0 };
    if (!bytes.empty())
        std::memcpy(data, bytes.data(), bytes.size());
    data[bytes.size()] = 0;
    return { data, bytes.size() };
}

void* allocArray(size_t count, size_t itemSize)
{
    return std::calloc(count, itemSize);
}

namespace {

struct DeferredRelease {
    void* handle;
    void (*release)(void*);
};

WTF::Lock releaseQueueLock;

WTF::Vector<DeferredRelease>& releaseQueue() WTF_REQUIRES_LOCK(releaseQueueLock)
{
    static NeverDestroyed<WTF::Vector<DeferredRelease>> queue;
    return queue.get();
}

} // namespace

} // namespace margen::glue

extern "C" {

MARGEN_API int32_t margen_abi_version(void)
{
    return MARGEN_ABI_VERSION;
}

MARGEN_API void margen_string_free(margen_string s)
{
    std::free(s.data);
}

MARGEN_API margen_status margen_last_error_code(void)
{
    return margen::glue::lastError().code;
}

MARGEN_API margen_string margen_last_error_name(void)
{
    return margen::glue::toCString(margen::glue::lastError().name);
}

MARGEN_API margen_string margen_last_error_message(void)
{
    return margen::glue::toCString(margen::glue::lastError().message);
}

MARGEN_API void margen_release_later(void* handle, void (*release)(void* handle))
{
    if (!handle || !release)
        return;
    WTF::Locker locker { margen::glue::releaseQueueLock };
    margen::glue::releaseQueue().append({ handle, release });
}

MARGEN_API void margen_drain_release_queue(void)
{
    WTF::Vector<margen::glue::DeferredRelease> pending;
    {
        WTF::Locker locker { margen::glue::releaseQueueLock };
        pending = std::exchange(margen::glue::releaseQueue(), { });
    }
    for (auto& item : pending)
        item.release(item.handle);
}

#define MARGEN_ARRAY_FREE(Name) \
    MARGEN_API void margen_##Name##_array_free(margen_##Name##_array a) { std::free(a.items); }
MARGEN_ARRAY_FREE(bool)
MARGEN_ARRAY_FREE(i8)
MARGEN_ARRAY_FREE(u8)
MARGEN_ARRAY_FREE(i16)
MARGEN_ARRAY_FREE(u16)
MARGEN_ARRAY_FREE(i32)
MARGEN_ARRAY_FREE(u32)
MARGEN_ARRAY_FREE(i64)
MARGEN_ARRAY_FREE(u64)
MARGEN_ARRAY_FREE(f32)
MARGEN_ARRAY_FREE(f64)
#undef MARGEN_ARRAY_FREE

MARGEN_API void margen_string_array_free(margen_string_array a)
{
    for (size_t i = 0; i < a.len; ++i)
        std::free(a.items[i].data);
    std::free(a.items);
}

} // extern "C"
