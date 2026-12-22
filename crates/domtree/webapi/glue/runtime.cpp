/*
 * Margen web API C ABI: the parts of the runtime that name WebCore types (exceptions to status codes) and the number and
 * boolean arrays of common.h. Everything else (strings, the last error, the release queue, the ABI version) is the
 * margen-abi crate.
 *
 * Part of the margen-bindgen output; copied unchanged into every generated tree. Built once, by the crate that exports
 * the `dom` group (docs/BINDINGS.md, section 17).
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "config.h"
#include "glue/MargenGlue.h"

#include "DOMException.h"
#include <cstdlib>

namespace margen::glue {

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
    // The name callers see (margen_last_error_name) follows from the status: "NotFoundError", "TypeError", ...
    auto code = exception.code();
    WTF::String message = exception.message();
    if (message.isEmpty() && code != WebCore::ExceptionCode::ExistingExceptionError)
        message = WebCore::DOMException::message(code);
    return setLastError(statusForCode(code), message);
}

void* allocArray(size_t count, size_t itemSize)
{
    return std::calloc(count, itemSize);
}

} // namespace margen::glue

extern "C" {

size_t margen_last_string_length(void)
{
    return margen::glue::lastStringLength;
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

} // extern "C"
