/*
 * TEST DOUBLE. Not shipped.
 *
 * A copy of the shared runtime header that margen-bindgen emits (crates/margen-bindgen/runtime/runtime.h), so that the
 * language packages can be tested before the real library exists. When the generator's header changes, update this copy;
 * bindings/templates/test_templates.py compares the function names the templates use against it.
 *
 * Margen web API C ABI: shared runtime types. The design is in docs/BINDINGS.md.
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#ifndef MARGEN_RUNTIME_H
#define MARGEN_RUNTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(MARGEN_BUILDING)
#    define MARGEN_API __declspec(dllexport)
#  else
#    define MARGEN_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__)
#  define MARGEN_API __attribute__((visibility("default")))
#else
#  define MARGEN_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The ABI version these headers describe. margen_abi_version() returns the library's; they must be equal. */
#define MARGEN_ABI_VERSION 1
MARGEN_API uint32_t margen_abi_version(void);

/* ---------------------------------------------------------------------------------------------------------------------
 * Status codes (docs/BINDINGS.md, section 9). 1 to 25 are the DOMException legacy codes.
 * ------------------------------------------------------------------------------------------------------------------- */

typedef int32_t margen_status;

enum {
    MARGEN_OK = 0,
    MARGEN_INDEX_SIZE_ERR = 1,
    MARGEN_HIERARCHY_REQUEST_ERR = 3,
    MARGEN_WRONG_DOCUMENT_ERR = 4,
    MARGEN_INVALID_CHARACTER_ERR = 5,
    MARGEN_NO_MODIFICATION_ALLOWED_ERR = 7,
    MARGEN_NOT_FOUND_ERR = 8,
    MARGEN_NOT_SUPPORTED_ERR = 9,
    MARGEN_INUSE_ATTRIBUTE_ERR = 10,
    MARGEN_INVALID_STATE_ERR = 11,
    MARGEN_SYNTAX_ERR = 12,
    MARGEN_INVALID_MODIFICATION_ERR = 13,
    MARGEN_NAMESPACE_ERR = 14,
    MARGEN_INVALID_ACCESS_ERR = 15,
    MARGEN_TYPE_MISMATCH_ERR = 17,
    MARGEN_SECURITY_ERR = 18,
    MARGEN_NETWORK_ERR = 19,
    MARGEN_ABORT_ERR = 20,
    MARGEN_URL_MISMATCH_ERR = 21,
    MARGEN_QUOTA_EXCEEDED_ERR = 22,
    MARGEN_TIMEOUT_ERR = 23,
    MARGEN_INVALID_NODE_TYPE_ERR = 24,
    MARGEN_DATA_CLONE_ERR = 25,
    MARGEN_ENCODING_ERROR = 100,
    MARGEN_NOT_READABLE_ERROR = 101,
    MARGEN_UNKNOWN_ERROR = 102,
    MARGEN_CONSTRAINT_ERROR = 103,
    MARGEN_DATA_ERROR = 104,
    MARGEN_TRANSACTION_INACTIVE_ERROR = 105,
    MARGEN_READONLY_ERROR = 106,
    MARGEN_VERSION_ERROR = 107,
    MARGEN_OPERATION_ERROR = 108,
    MARGEN_NOT_ALLOWED_ERROR = 109,
    MARGEN_TYPE_ERROR = 200,
    MARGEN_RANGE_ERROR = 201,
    MARGEN_OUT_OF_MEMORY_ERROR = 300
};

/* ---------------------------------------------------------------------------------------------------------------------
 * Strings: UTF-8 with an explicit length (section 3).
 * ------------------------------------------------------------------------------------------------------------------- */

/* A borrowed string passed in. data == NULL means null. Need not be NUL terminated. */
typedef struct margen_str {
    const char* data;
    size_t len;
} margen_str;

/* An owned string returned. data == NULL means null; otherwise data[len] == 0. Free with margen_string_free. */
typedef struct margen_string {
    char* data;
    size_t len;
} margen_string;

MARGEN_API void margen_string_free(margen_string s);

/* Copies the string's len bytes to destination (which holds len bytes), then frees it as margen_string_free does. */
MARGEN_API void margen_string_copy_and_free(margen_string s, char* destination);

/* Not in margen/abi.h: it is declared in the generated margen/common.h. The length in bytes of the string that the most
 * recent function returning a margen_string by value returned on this thread (0 for a null string). It exists for
 * foreign function interfaces that cannot return a two-word struct (Bun's bun:ffi): they read the string's address as
 * the return value and its length from here. See docs/BINDINGS.md, "Other languages". */
MARGEN_API size_t margen_last_string_length(void);

/* The last error on this thread: kept until the next failing call. The returned strings are owned. */
MARGEN_API margen_status margen_last_error_code(void);
MARGEN_API margen_string margen_last_error_name(void);
MARGEN_API margen_string margen_last_error_message(void);
/* Makes `message` the last error on this thread, and returns `status`. */
MARGEN_API margen_status margen_set_last_error(margen_status status, margen_str message);

/* Releases user data given with a callback. */
typedef void (*margen_free_fn)(void* user_data);

/* Releasing handles from another thread (section 18): margen_release_later is thread-safe and queues the call;
 * margen_drain_release_queue runs the queued releases, returns how many, and like every call may be made on any thread. */
MARGEN_API void margen_release_later(void* handle, void (*release)(void* handle));
MARGEN_API size_t margen_drain_release_queue(void);

/* Any thread may call any function: the real library hands a call from another thread to its document thread, and the
 * double lets one thread at a time into its functions (see margen_testdouble.c). */
MARGEN_API bool margen_init(void);
MARGEN_API bool margen_init_document_thread(void);
MARGEN_API bool margen_is_document_thread(void);

/* Run a job on the document thread and wait for it (the double runs it on the calling thread, one at a time with the
 * API's other calls), or queue it and return at once (the double runs it on a thread of its own). */
typedef void (*margen_job_fn)(void* context);
MARGEN_API bool margen_run_on_document_thread(margen_job_fn job, void* context);
MARGEN_API bool margen_post_to_document_thread(margen_job_fn job, void* context);

/* ---------------------------------------------------------------------------------------------------------------------
 * Nullable numbers and booleans (section 3).
 * ------------------------------------------------------------------------------------------------------------------- */

#define MARGEN_OPTIONAL(name, type) typedef struct margen_optional_##name { bool has_value; type value; } margen_optional_##name
MARGEN_OPTIONAL(bool, bool);
MARGEN_OPTIONAL(i8, int8_t);
MARGEN_OPTIONAL(u8, uint8_t);
MARGEN_OPTIONAL(i16, int16_t);
MARGEN_OPTIONAL(u16, uint16_t);
MARGEN_OPTIONAL(i32, int32_t);
MARGEN_OPTIONAL(u32, uint32_t);
MARGEN_OPTIONAL(i64, int64_t);
MARGEN_OPTIONAL(u64, uint64_t);
MARGEN_OPTIONAL(f32, float);
MARGEN_OPTIONAL(f64, double);
#undef MARGEN_OPTIONAL

/* ---------------------------------------------------------------------------------------------------------------------
 * Sequences of numbers, booleans and strings (section 6). Slices are borrowed inputs; arrays are owned outputs.
 * ------------------------------------------------------------------------------------------------------------------- */

#define MARGEN_SEQUENCE(name, type) \
    typedef struct margen_##name##_slice { const type* items; size_t len; } margen_##name##_slice; \
    typedef struct margen_##name##_array { type* items; size_t len; } margen_##name##_array; \
    MARGEN_API void margen_##name##_array_free(margen_##name##_array a)
MARGEN_SEQUENCE(bool, bool);
MARGEN_SEQUENCE(i8, int8_t);
MARGEN_SEQUENCE(u8, uint8_t);
MARGEN_SEQUENCE(i16, int16_t);
MARGEN_SEQUENCE(u16, uint16_t);
MARGEN_SEQUENCE(i32, int32_t);
MARGEN_SEQUENCE(u32, uint32_t);
MARGEN_SEQUENCE(i64, int64_t);
MARGEN_SEQUENCE(u64, uint64_t);
MARGEN_SEQUENCE(f32, float);
MARGEN_SEQUENCE(f64, double);
#undef MARGEN_SEQUENCE

typedef struct margen_str_slice {
    const margen_str* items;
    size_t len;
} margen_str_slice;

typedef struct margen_string_array {
    margen_string* items;
    size_t len;
} margen_string_array;

/* Frees every string, then the array. */
MARGEN_API void margen_string_array_free(margen_string_array a);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_RUNTIME_H */
