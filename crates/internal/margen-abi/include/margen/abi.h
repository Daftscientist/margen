/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/abi.h: the runtime every Margen C binding is built on.
 *
 * Margen's web APIs (DOM, CSSOM, events, observers, ...) are exported as plain C functions, one header per
 * group of interfaces (margen/dom.h, margen/html.h, ...). Those headers are generated; this one is not. It
 * defines the pieces all of them share:
 *
 *   - MARGEN_API and the version query                     (section "Version and linkage")
 *   - strings: margen_str in, margen_string out            (section "Strings")
 *   - status codes and the last error of the thread         (section "Errors")
 *   - optional values for numbers and booleans              (section "Optional values")
 *   - the conventions for handles and callbacks             (sections "Handles" and "Callbacks")
 *   - the document thread and the release queue             (section "Threads")
 *
 * The full design, with the reasons behind each rule, is docs/BINDINGS.md. This header is plain C99 and also
 * compiles as C++. It names no engine type, so any crate can export functions that use it.
 */
#ifndef MARGEN_ABI_H
#define MARGEN_ABI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ==== Version and linkage ================================================================================= */

/*
 * MARGEN_API marks every exported function. Margen's crates are static libraries, so on Windows it is empty
 * unless MARGEN_SHARED is defined (a program that builds Margen into a DLL defines MARGEN_SHARED everywhere
 * and MARGEN_BUILDING_SHARED while building the DLL itself).
 */
#if defined(_WIN32)
#  if defined(MARGEN_SHARED) && defined(MARGEN_BUILDING_SHARED)
#    define MARGEN_API __declspec(dllexport)
#  elif defined(MARGEN_SHARED)
#    define MARGEN_API __declspec(dllimport)
#  else
#    define MARGEN_API
#  endif
#elif defined(__GNUC__) || defined(__clang__)
#  define MARGEN_API __attribute__((visibility("default")))
#else
#  define MARGEN_API
#endif

/*
 * The version of the ABI this header describes. It changes whenever a published function signature or struct
 * layout changes incompatibly; adding functions, handle types, enumeration values or trailing dictionary
 * members does not change it.
 */
#define MARGEN_ABI_VERSION 1

/*
 * The ABI version of the library that is actually linked. A binding calls this once when it loads and refuses
 * to run if the result differs from the MARGEN_ABI_VERSION it was generated for.
 */
MARGEN_API uint32_t margen_abi_version(void);

/* ==== Strings ============================================================================================== */

/*
 * All text crosses the ABI as UTF-8 with an explicit length.
 *
 * margen_str is a BORROWED string passed IN: it points at the caller's bytes for the duration of one call.
 * The bytes need not end with a NUL and may contain NUL. Invalid UTF-8 is replaced with U+FFFD (as
 * TextDecoder does), so passing bytes never fails.
 *
 * Null and empty are different: a nullable string argument (DOMString? in WebIDL) is null when data is NULL;
 * the empty string has a non-NULL data and len == 0. Passing data == NULL with len != 0 is a programming error.
 */
typedef struct margen_str {
    const char* data;
    size_t len;
} margen_str;

/*
 * margen_string is an OWNED string passed OUT. The caller owns it and frees it exactly once with
 * margen_string_free. It is always valid UTF-8 (WebCore's unpaired UTF-16 surrogates become U+FFFD) and always
 * NUL terminated as a convenience for C: data[len] == 0, and len does not count the terminator.
 * A null result (a nullable string that is null) has data == NULL and len == 0; freeing it does nothing.
 */
typedef struct margen_string {
    char* data;
    size_t len;
} margen_string;

/* Free an owned string. Freeing a null string is allowed and does nothing. */
MARGEN_API void margen_string_free(margen_string string);

/*
 * Copy an owned string's len bytes (without the terminator) to destination, then free it as margen_string_free does.
 * destination must hold string.len bytes; nothing is written for a null or empty string. For bindings that cannot read
 * native memory at an address they were given: they read the string into memory of their own and give it back in the
 * same call (Bun's bun:ffi misreads some addresses that it did not produce itself; see bindings/js/lib/backends/bun.js).
 */
MARGEN_API void margen_string_copy_and_free(margen_string string, char* destination);

/* A borrowed list of borrowed strings, for sequence<DOMString> arguments. Null when items is NULL. */
typedef struct margen_str_slice {
    const margen_str* items;
    size_t len;
} margen_str_slice;

/* An owned array of owned strings, for sequence<DOMString> results. Free it with margen_string_array_free. */
typedef struct margen_string_array {
    margen_string* items;
    size_t len;
} margen_string_array;

/* Free every string in the array, then the array. Freeing an empty array (items == NULL) does nothing. */
MARGEN_API void margen_string_array_free(margen_string_array array);

/* A margen_str for a NUL-terminated C string, or the null string when s is NULL. Borrowed: s must outlive it. */
static inline margen_str margen_str_from_cstr(const char* s)
{
    margen_str result;
    size_t n = 0;
    if (s) {
        while (s[n])
            n++;
    }
    result.data = s;
    result.len = n;
    return result;
}

/* A borrowed view of an owned string, to pass a result straight back in as an argument. */
static inline margen_str margen_string_view(margen_string s)
{
    margen_str result;
    result.data = s.data;
    result.len = s.len;
    return result;
}

/* ==== Errors =============================================================================================== */

/*
 * Every function that can fail returns a margen_status: MARGEN_OK (0) or one of the codes below. Where
 * JavaScript would throw a DOMException, TypeError or RangeError, Margen returns its code.
 *
 * After a failure, margen_last_error_message() and margen_last_error_name() describe it. The last error is
 * kept per thread until the next failure on that thread; a successful call never clears it.
 *
 * Which functions return a status (operations, setters and constructors always do; getters only when the IDL
 * says they may throw) is decided by docs/BINDINGS.md, section 9.
 */
typedef int32_t margen_status;

#define MARGEN_OK 0

/* DOMException names with a legacy code: the numbers DOMException.code has in every browser. */
#define MARGEN_INDEX_SIZE_ERR 1
#define MARGEN_HIERARCHY_REQUEST_ERR 3
#define MARGEN_WRONG_DOCUMENT_ERR 4
#define MARGEN_INVALID_CHARACTER_ERR 5
#define MARGEN_NO_MODIFICATION_ALLOWED_ERR 7
#define MARGEN_NOT_FOUND_ERR 8
#define MARGEN_NOT_SUPPORTED_ERR 9
#define MARGEN_INUSE_ATTRIBUTE_ERR 10
#define MARGEN_INVALID_STATE_ERR 11
#define MARGEN_SYNTAX_ERR 12
#define MARGEN_INVALID_MODIFICATION_ERR 13
#define MARGEN_NAMESPACE_ERR 14
#define MARGEN_INVALID_ACCESS_ERR 15
#define MARGEN_TYPE_MISMATCH_ERR 17
#define MARGEN_SECURITY_ERR 18
#define MARGEN_NETWORK_ERR 19
#define MARGEN_ABORT_ERR 20
#define MARGEN_URL_MISMATCH_ERR 21
#define MARGEN_QUOTA_EXCEEDED_ERR 22
#define MARGEN_TIMEOUT_ERR 23
#define MARGEN_INVALID_NODE_TYPE_ERR 24
#define MARGEN_DATA_CLONE_ERR 25

/* DOMException names without a legacy code (DOMException.code is 0 for these in a browser). */
#define MARGEN_ENCODING_ERROR 100
#define MARGEN_NOT_READABLE_ERROR 101
#define MARGEN_UNKNOWN_ERROR 102
#define MARGEN_CONSTRAINT_ERROR 103
#define MARGEN_DATA_ERROR 104
#define MARGEN_TRANSACTION_INACTIVE_ERROR 105
#define MARGEN_READONLY_ERROR 106
#define MARGEN_VERSION_ERROR 107
#define MARGEN_OPERATION_ERROR 108
#define MARGEN_NOT_ALLOWED_ERROR 109

/* WebIDL's simple exceptions. */
#define MARGEN_TYPE_ERROR 200
#define MARGEN_RANGE_ERROR 201

/* The engine could not allocate memory for the result. */
#define MARGEN_OUT_OF_MEMORY_ERROR 300

/*
 * The exception name for a status ("SyntaxError" for MARGEN_SYNTAX_ERR, "TypeError" for MARGEN_TYPE_ERROR), as
 * a static NUL-terminated string the caller must not free. NULL for MARGEN_OK and for codes this library does
 * not know.
 */
MARGEN_API const char* margen_status_name(margen_status status);

/* The status for an exception name, the reverse of margen_status_name. MARGEN_UNKNOWN_ERROR for an unknown name. */
MARGEN_API margen_status margen_status_from_name(margen_str name);

/* The status of the last failure on this thread, or MARGEN_OK if nothing has failed on it yet. */
MARGEN_API margen_status margen_last_error_code(void);

/*
 * The exception name of the last failure on this thread ("SyntaxError"), as an owned string to free with
 * margen_string_free. The null string if nothing has failed on this thread yet.
 */
MARGEN_API margen_string margen_last_error_name(void);

/*
 * The human-readable message of the last failure on this thread ("The string did not match the expected
 * pattern."), as an owned string to free with margen_string_free. Empty if the engine gave no message; the
 * null string if nothing has failed on this thread yet.
 */
MARGEN_API margen_string margen_last_error_message(void);

/*
 * Record a failure as this thread's last error and return status (so `return margen_set_last_error(...)`
 * works). Engine functions do this themselves; it is exported for code that implements a Margen-style
 * function outside the engine, such as a host adapter. Setting MARGEN_OK is a programming error.
 */
MARGEN_API margen_status margen_set_last_error(margen_status status, margen_str message);

/* ==== Optional values ====================================================================================== */

/*
 * A nullable number or boolean (long? or boolean? in WebIDL) is passed as one of these: has_value false means
 * null (or, for an optional argument, "not passed"). Handles, strings and sequences have their own null form
 * (NULL pointer) and need no wrapper. Enumerations get their own optional struct in their group's header.
 */
#define MARGEN_DEFINE_OPTIONAL(name, type) \
    typedef struct margen_optional_##name { \
        bool has_value; \
        type value; \
    } margen_optional_##name;

MARGEN_DEFINE_OPTIONAL(bool, bool)
MARGEN_DEFINE_OPTIONAL(i8, int8_t)
MARGEN_DEFINE_OPTIONAL(u8, uint8_t)
MARGEN_DEFINE_OPTIONAL(i16, int16_t)
MARGEN_DEFINE_OPTIONAL(u16, uint16_t)
MARGEN_DEFINE_OPTIONAL(i32, int32_t)
MARGEN_DEFINE_OPTIONAL(u32, uint32_t)
MARGEN_DEFINE_OPTIONAL(i64, int64_t)
MARGEN_DEFINE_OPTIONAL(u64, uint64_t)
MARGEN_DEFINE_OPTIONAL(f32, float)
MARGEN_DEFINE_OPTIONAL(f64, double)

/* ==== Handles ============================================================================================== */

/*
 * Every WebIDL interface is an opaque handle type, declared in its group's header:
 *
 *     typedef struct margen_node margen_node;
 *     margen_node* margen_node_retain(margen_node* node);      adds a reference, returns node
 *     void         margen_node_release(margen_node* node);     drops one reference
 *     void         margen_node_release_later(margen_node* node);   the same, from any thread (see "Threads")
 *
 * A handle owns one reference to a reference-counted engine object:
 *   - every handle a function RETURNS is a new reference: release it exactly once;
 *   - every handle you PASS IN is borrowed: the function does not take your reference;
 *   - releasing your last reference never destroys an object still in use (a node in a document is kept
 *     alive by its parent), so as long as you hold a handle the object exists.
 * Releasing NULL does nothing; retaining NULL returns NULL.
 *
 * All handles of one object, whatever interface they are typed as, have the same pointer value (the address
 * of the object's root-interface part), so upcasts are pointer casts and two handles name the same object
 * exactly when they are equal after casting to the same interface. See docs/BINDINGS.md, sections 2 and 12.
 */

/* The signature of a release function that takes any handle, for margen_release_later. */
typedef void (*margen_release_fn)(void* handle);

/* ==== Callbacks ============================================================================================ */

/*
 * A WebIDL callback function becomes a struct of three fields, passed by value:
 *
 *     typedef struct margen_<name> {
 *         void (*invoke)(void* user_data, <arguments>);   see "Threads" for the thread
 *         void* user_data;                                passed back to invoke and free_user_data
 *         margen_free_fn free_user_data;                  may be NULL
 *     } margen_<name>;
 *
 * The engine keeps the struct for as long as it may call it, then calls free_user_data(user_data) exactly
 * once, so a language can release the closure stored in user_data. Both run on the thread whose call caused them
 * (see "Threads"). Rules for every callback:
 *   - it runs synchronously, from inside an engine call;
 *   - its handle arguments are borrowed for the duration of the call (retain one to keep it);
 *   - it may call back into the engine (re-entrancy is allowed);
 *   - it cannot fail, and no exception or panic may unwind out of it.
 * Callback interfaces such as EventListener are handles instead, created by margen_<name>_new(invoke,
 * user_data, free_user_data), because the web platform compares them by identity.
 */
typedef void (*margen_free_fn)(void* user_data);

/* ==== Threads ============================================================================================== */

/*
 * The engine belongs to one thread, the DOCUMENT THREAD (WebKit's main thread: the engine thread the library
 * starts on the first call, or the thread that called margen_init_document_thread() first). Any thread may call any
 * function:
 *
 *   - A call on the document thread runs directly.
 *   - A call on any other thread is handed to the document thread, which runs it while the caller waits; the
 *     result, the status and the last error come back to the caller as if it had run the call itself. Calls from
 *     different threads run one at a time, in the order they arrive.
 *   - A callback (an event listener, an observer, a node filter) and the freeing of its user data run on the thread
 *     whose call caused them, while that call waits; so a listener you register on one thread runs on whichever
 *     thread dispatches the event. A callback may call any function again. It does not run on the document thread
 *     unless the call came from there. Callbacks of work that margen_run_on_document_thread or
 *     margen_post_to_document_thread runs, which itself runs on the document thread, run on the document thread.
 *   - Retaining and releasing are calls like the others. margen_<name>_release_later never waits: use it where
 *     blocking is wrong, such as a garbage collector's finaliser.
 *
 * The one thing to avoid is waiting, inside a callback or a job run by margen_run_on_document_thread, for another
 * thread that is calling a function, or for a lock that such a thread holds: the document thread is busy with your
 * call until the callback or job returns, so the two would wait for each other.
 *
 * If the document thread cannot run the call (a thread of the program's own took the engine with
 * margen_init_document_thread(), or the engine thread could not start), a function that returns a
 * status returns MARGEN_INVALID_STATE_ERR with a message that says so, and any other function returns zero or NULL.
 */

/*
 * Make the calling thread the document thread, unless one has been chosen already. This is only for a program that
 * runs the engine on a thread of its own and wants calls on that thread to cost nothing more than the call itself;
 * the library starts its own engine thread otherwise. A thread that does this owns the engine: calls from other
 * threads cannot be handed to it and fail (see above), so use it only in a program that makes every call on that
 * one thread; a release on another thread does nothing then, so queue it with margen_release_later. Returns true if the calling thread is the document thread (also on later calls from that thread),
 * false if another thread was chosen earlier.
 */
MARGEN_API bool margen_init_document_thread(void);

/* True if the calling thread is the document thread. Safe to call from any thread. */
MARGEN_API bool margen_is_document_thread(void);

typedef void (*margen_job_fn)(void* context);

/*
 * Run job(context) on the document thread and wait for it. On the document thread it runs at once. Everything the
 * job does is a direct call, so many calls cost one hand-over (this is what window.batch does), and the job's
 * callbacks run on the document thread. Returns false, without running the job, if the document thread cannot run
 * it (see above).
 */
MARGEN_API bool margen_run_on_document_thread(margen_job_fn job, void* context);

/*
 * Queue job(context) for the document thread and return at once. The job runs after the jobs and calls queued
 * before it, also when the caller is the document thread; there is no result. Returns false, without queuing the job,
 * if the document thread cannot run it. For programs that must not block (an event loop that completes a promise or a
 * future from the job).
 *
 * Two exceptions. A call made before the library has started its thread waits for it to start. On a document thread the
 * program chose itself (margen_init_document_thread) nothing reads a queue, so the job runs at once, in place.
 */
MARGEN_API bool margen_post_to_document_thread(margen_job_fn job, void* context);

/*
 * Queue release(handle) to run on the document thread. Safe to call from any thread and never waits. This is for
 * languages whose garbage collector finalises objects on another thread (C#, Java, Go, Python with threads): the
 * finaliser queues the release, and the document thread performs it the next time margen_drain_release_queue()
 * runs. Each handle type also has a typed margen_<name>_release_later.
 */
MARGEN_API void margen_release_later(void* handle, margen_release_fn release);

/*
 * Run every queued release, including releases queued while draining, and return how many ran. It is a call like
 * the others, so any thread may make it; Margen's page runtime calls it as part of running pending work.
 */
MARGEN_API size_t margen_drain_release_queue(void);

/* ==== Test support ========================================================================================= */

/*
 * Counters for the tests of a language binding (bindings/conformance): they show whether a binding leaks a
 * reference or a string, or calls the engine from a thread other than the document thread. They count nothing
 * until margen_testing_enable() is called. Call it once, on the document thread, before any other engine
 * function: a string or an object handed out before it is not counted. Counting costs a little on every call
 * that takes or returns a handle, so programs that are not tests leave it off.
 */
MARGEN_API void margen_testing_enable(void);

/*
 * The engine objects that functions have returned since counting began and that are still alive, each counted
 * once however many handles name it. An object stays alive while a handle or the engine holds it (a node in a
 * tree, a listener on a target). Objects that live inside another one (an element's classList) are not counted.
 * Call on the document thread.
 */
MARGEN_API int32_t margen_testing_live_objects(void);

/* Strings handed out since counting began and not yet given back with margen_string_free or
 * margen_string_array_free. */
MARGEN_API int32_t margen_testing_live_strings(void);

/* Releases queued with margen_release_later that margen_drain_release_queue has not run yet. */
MARGEN_API int32_t margen_testing_pending_releases(void);

/* Calls, since counting began, that reached the engine on a thread other than the document thread. Calls from other
 * threads are handed over, so this stays 0 unless a binding bypasses the hand-over. */
MARGEN_API int32_t margen_testing_wrong_thread_calls(void);

/* Calls, since counting began, that were handed to the document thread from another one. */
MARGEN_API int32_t margen_testing_handed_over_calls(void);

/* Callbacks, since counting began, that ran on a thread other than the document thread (the thread of the call that
 * caused them). */
MARGEN_API int32_t margen_testing_callbacks_on_caller(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MARGEN_ABI_H */
