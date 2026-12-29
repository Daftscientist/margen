/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * margen/loader.h: Margen's loader for C.
 *
 * The engine asks the host for every style sheet, font, image and other subresource a page needs through one hook,
 * load(request) -> response, and applies the answers as a browser does. The hook answers through a reply, at once
 * or later, from any thread. Nothing else in the engine reads files or opens sockets.
 *
 *   hooks        margen_load_hook_new(load, user_data, free_user_data); the request and reply functions
 *   controls     margen_load_controls_*: allow and deny rules, private-address blocking (on by default), limits, a
 *                shared cache, recording, and a log, around any hook
 *   recordings   margen_load_recording_*: save every answer once, then replay them with no hook at all
 *   loading      margen_load_fetch (one request, waiting for the answer) and margen_loader_* (the requests of one
 *                document, applied on the document thread)
 *
 * Conventions are those of margen/abi.h: margen_str arguments are borrowed for the call, every handle a function
 * returns is a new reference or a new object to release or free once, failures return a margen_status and set the
 * thread's last error. Text and bytes come out through copy functions: f(object, destination, capacity) copies at
 * most capacity bytes to destination and returns the full length, so a caller can ask for the length first with a
 * NULL destination. Functions that read something that may be absent return MARGEN_LOAD_ABSENT for it.
 *
 * Threads: any thread may use hooks, controls, caches, recordings, requests, responses and replies. A hook is called on
 * the thread that loads through it: for a window, the thread that called margen_window_loaded() or
 * margen_window_poll_loaded() (margen/window.h), and never while the engine waits for that thread, so a hook may call any
 * function of the library. Two windows that share a hook and load on two threads call it on both, at the same time.
 * Only a margen_loader belongs to the document thread.
 */
#ifndef MARGEN_LOADER_H
#define MARGEN_LOADER_H

#include <margen/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* What a copy function returns for something that is not there (a header the response does not have). */
#define MARGEN_LOAD_ABSENT ((size_t)-1)

/* What a request is for. The kind decides the Content-Security-Policy directive and can be allowed or refused. */
typedef enum margen_load_kind {
    MARGEN_LOAD_KIND_STYLE = 0,        /* <link rel=stylesheet>, @import, <?xml-stylesheet?> */
    MARGEN_LOAD_KIND_FONT = 1,         /* @font-face src */
    MARGEN_LOAD_KIND_IMAGE = 2,        /* <img>, background-image, SVG <image> */
    MARGEN_LOAD_KIND_OBJECT = 3,       /* <object> and <embed> data */
    MARGEN_LOAD_KIND_SVG_DOCUMENT = 4, /* <use href=other.svg#id>, SVG references by URL */
    MARGEN_LOAD_KIND_OTHER = 5
} margen_load_kind;

/* The Fetch mode: whether a cross-origin answer must pass the CORS check. */
typedef enum margen_load_mode {
    MARGEN_LOAD_MODE_NO_CORS = 0,
    MARGEN_LOAD_MODE_CORS = 1,
    MARGEN_LOAD_MODE_SAME_ORIGIN = 2
} margen_load_mode;

/* Why a load gave no response. */
typedef enum margen_load_error_kind {
    MARGEN_LOAD_ERROR_NETWORK = 0,        /* the source could not be reached or failed */
    MARGEN_LOAD_ERROR_REFUSED = 1,        /* a rule refused it, or there is no hook */
    MARGEN_LOAD_ERROR_TIMEOUT = 2,        /* a time limit passed */
    MARGEN_LOAD_ERROR_LIMIT_EXCEEDED = 3, /* a byte, request or redirect limit was reached */
    MARGEN_LOAD_ERROR_NOT_FOUND = 4,      /* nothing is there: a missing file, a request missing from a recording */
    MARGEN_LOAD_ERROR_CANCELLED = 5       /* given up before an answer came */
} margen_load_error_kind;

/* The limits of margen_load_controls_limit. Byte counts are bytes of response bodies; times are milliseconds. */
typedef enum margen_load_limit {
    MARGEN_LOAD_LIMIT_RESPONSE_BYTES = 0,  /* bytes in one response */
    MARGEN_LOAD_LIMIT_TOTAL_BYTES = 1,     /* bytes in every response together */
    MARGEN_LOAD_LIMIT_REQUESTS = 2,        /* requests, each redirect counting as one */
    MARGEN_LOAD_LIMIT_REDIRECTS = 3,       /* redirects in a row for one load */
    MARGEN_LOAD_LIMIT_CONCURRENT = 4,      /* requests the hook works on at once; more wait */
    MARGEN_LOAD_LIMIT_REQUEST_TIMEOUT = 5, /* milliseconds from asking the hook to its answer */
    MARGEN_LOAD_LIMIT_PAGE_TIMEOUT = 6     /* milliseconds from the first request on */
} margen_load_limit;

typedef struct margen_load_request margen_load_request;
typedef struct margen_load_response margen_load_response;
typedef struct margen_load_reply margen_load_reply;
typedef struct margen_load_hook margen_load_hook;
typedef struct margen_load_outcome margen_load_outcome;
typedef struct margen_load_controls margen_load_controls;
typedef struct margen_load_cache margen_load_cache;
typedef struct margen_load_recording margen_load_recording;
typedef struct margen_loader margen_loader;

/* ==== Requests ============================================================================================== */

/*
 * A request is given to a hook borrowed, for the duration of its call: copy what you keep. A program that makes its
 * own requests (to call margen_load_fetch) creates one with margen_load_request_new and frees it.
 */
MARGEN_API margen_load_request* margen_load_request_new(margen_str url, margen_load_kind kind);
MARGEN_API void margen_load_request_free(margen_load_request* request);
MARGEN_API void margen_load_request_set_mode(margen_load_request* request, margen_load_mode mode);
/* Sets header name, replacing earlier headers of that name. */
MARGEN_API void margen_load_request_set_header(margen_load_request* request, margen_str name, margen_str value);
/* The serialized origin of the document that asks ("https://example.com"); "null" for an opaque origin. */
MARGEN_API void margen_load_request_set_origin(margen_load_request* request, margen_str origin);
MARGEN_API void margen_load_request_set_redirects(margen_load_request* request, uint32_t redirects);

/* The absolute URL. */
MARGEN_API size_t margen_load_request_url(const margen_load_request* request, char* destination, size_t capacity);
/* "GET". */
MARGEN_API size_t margen_load_request_method(const margen_load_request* request, char* destination, size_t capacity);
MARGEN_API margen_load_kind margen_load_request_kind(const margen_load_request* request);
MARGEN_API margen_load_mode margen_load_request_mode(const margen_load_request* request);
/* The requesting document's origin, "null" for an opaque one; MARGEN_LOAD_ABSENT when the request names none. */
MARGEN_API size_t margen_load_request_origin(const margen_load_request* request, char* destination, size_t capacity);
/* How many redirects led to this request (0 for the first). */
MARGEN_API uint32_t margen_load_request_redirects(const margen_load_request* request);
MARGEN_API size_t margen_load_request_header_count(const margen_load_request* request);
/* The name and value of header index (in order); MARGEN_LOAD_ABSENT past the last. */
MARGEN_API size_t margen_load_request_header_name(const margen_load_request* request, size_t index, char* destination, size_t capacity);
MARGEN_API size_t margen_load_request_header_value(const margen_load_request* request, size_t index, char* destination, size_t capacity);
/* The value of the first header named name (ASCII case-insensitive); MARGEN_LOAD_ABSENT when there is none. */
MARGEN_API size_t margen_load_request_header(const margen_load_request* request, margen_str name, char* destination, size_t capacity);

/* ==== Responses ============================================================================================= */

/*
 * A response with this HTTP status (200 for a successful load, 404, a 3xx redirect with a Location header, ...), no
 * headers and an empty body. Give it to margen_load_reply_send, which takes it, or free it.
 */
MARGEN_API margen_load_response* margen_load_response_new(uint16_t status);
MARGEN_API void margen_load_response_free(margen_load_response* response);
/* Sets header name, replacing earlier headers of that name. Content-Type decides how the engine reads the body. */
MARGEN_API void margen_load_response_set_header(margen_load_response* response, margen_str name, margen_str value);
/* Copies length bytes as the body. */
MARGEN_API void margen_load_response_set_body(margen_load_response* response, const uint8_t* body, size_t length);
/* The URL the response is for, when it is not the request's. */
MARGEN_API void margen_load_response_set_url(margen_load_response* response, margen_str url);

MARGEN_API uint16_t margen_load_response_status(const margen_load_response* response);
MARGEN_API size_t margen_load_response_body(const margen_load_response* response, uint8_t* destination, size_t capacity);
/* The value of the first header named name; MARGEN_LOAD_ABSENT when there is none. */
MARGEN_API size_t margen_load_response_header(const margen_load_response* response, margen_str name, char* destination, size_t capacity);
MARGEN_API size_t margen_load_response_url(const margen_load_response* response, char* destination, size_t capacity);
/* The status text ("OK", "Not Found"): the usual reason phrase of the status unless the hook set another. */
MARGEN_API size_t margen_load_response_status_text(const margen_load_response* response, char* destination, size_t capacity);
/* Sets the status text. */
MARGEN_API void margen_load_response_set_status_text(margen_load_response* response, margen_str text);
/* The headers in order, by index (0 to count - 1); MARGEN_LOAD_ABSENT past the end. */
MARGEN_API size_t margen_load_response_header_count(const margen_load_response* response);
MARGEN_API size_t margen_load_response_header_name(const margen_load_response* response, size_t index, char* destination, size_t capacity);
MARGEN_API size_t margen_load_response_header_value(const margen_load_response* response, size_t index, char* destination, size_t capacity);

/* ==== Hooks and replies ===================================================================================== */

/*
 * The hook function: start loading request and answer through reply, now or later, from any thread, with one of
 * margen_load_reply_send, margen_load_reply_fail or margen_load_reply_drop. The first answer counts: answering a reply
 * again does nothing (a response given with it is freed), and so does answering after the window is gone or the
 * request's time ran out. request is borrowed for the call; copy what you keep.
 */
typedef void (*margen_load_fn)(void* user_data, const margen_load_request* request, margen_load_reply* reply);

/* A hook from a function. free_user_data (may be NULL) is called once, when the last reference to the hook is
 * released, on the thread that releases it (a window releases its hook on the thread that releases the window). */
MARGEN_API margen_load_hook* margen_load_hook_new(margen_load_fn load, void* user_data, margen_free_fn free_user_data);
MARGEN_API margen_load_hook* margen_load_hook_retain(margen_load_hook* hook);
MARGEN_API void margen_load_hook_release(margen_load_hook* hook);

/* Answers with response. Takes the reply and the response. Any thread. */
MARGEN_API void margen_load_reply_send(margen_load_reply* reply, margen_load_response* response);
/* Answers with an error. Takes the reply. Any thread. */
MARGEN_API void margen_load_reply_fail(margen_load_reply* reply, margen_load_error_kind kind, margen_str message);
/* Gives up without answering: the load ends as MARGEN_LOAD_ERROR_CANCELLED. Takes the reply. Any thread. */
MARGEN_API void margen_load_reply_drop(margen_load_reply* reply);

/* ==== Outcomes and one-off loads ============================================================================ */

/*
 * Loads request through hook and waits for the answer, letting the hook work meanwhile. Never NULL; free the outcome.
 * For tests and simple programs: in a document, the engine makes the requests (margen_loader_*).
 */
MARGEN_API margen_load_outcome* margen_load_fetch(margen_load_hook* hook, const margen_load_request* request);
MARGEN_API void margen_load_outcome_free(margen_load_outcome* outcome);
/* True if a response came (whatever its status). */
MARGEN_API bool margen_load_outcome_ok(const margen_load_outcome* outcome);
/* The response, borrowed from the outcome; NULL when no response came. */
MARGEN_API const margen_load_response* margen_load_outcome_response(const margen_load_outcome* outcome);
/* Why no response came (meaningless when one did). */
MARGEN_API margen_load_error_kind margen_load_outcome_error_kind(const margen_load_outcome* outcome);
MARGEN_API size_t margen_load_outcome_error_message(const margen_load_outcome* outcome, char* destination, size_t capacity);

/* ==== Controls ============================================================================================== */

/*
 * Controls around inner (which it retains), with no rules and no limits, refusing private and local addresses. Set
 * them up, then take the hook with margen_load_controls_hook; after that the settings are fixed (setting one fails
 * with MARGEN_INVALID_STATE_ERR) and the log, request and byte counts can be read.
 */
MARGEN_API margen_load_controls* margen_load_controls_new(margen_load_hook* inner);
MARGEN_API void margen_load_controls_release(margen_load_controls* controls);
/*
 * Adds an allow or a deny rule. Each part that is not the null string must match: scheme ("https"), host
 * ("example.com", "*.example.com" for its subdomains, "*"), url (a pattern of the whole URL where * is any run of
 * characters); kind is a margen_load_kind, or -1 for any. Deny rules win; once there is an allow rule, a request must
 * match one.
 */
MARGEN_API margen_status margen_load_controls_allow(margen_load_controls* controls, margen_str scheme, margen_str host, margen_str url, int32_t kind);
MARGEN_API margen_status margen_load_controls_deny(margen_load_controls* controls, margen_str scheme, margen_str host, margen_str url, int32_t kind);
/* Lets requests reach private and local addresses, which are refused by default. */
MARGEN_API margen_status margen_load_controls_allow_private_addresses(margen_load_controls* controls, bool allow);
MARGEN_API margen_status margen_load_controls_limit(margen_load_controls* controls, margen_load_limit limit, uint64_t value);
/* Answers from cache when it has the response and keeps new ones in it (the cache is shared, not copied). */
MARGEN_API margen_status margen_load_controls_cache(margen_load_controls* controls, margen_load_cache* cache);
/* Adds every answer of the inner hook to recording. */
MARGEN_API margen_status margen_load_controls_record(margen_load_controls* controls, margen_load_recording* recording);
/* Sets header name on every request that does not set it ("User-Agent"). */
MARGEN_API margen_status margen_load_controls_header(margen_load_controls* controls, margen_str name, margen_str value);
/* The controls as a hook (a new reference). The settings are fixed from now on. */
MARGEN_API margen_load_hook* margen_load_controls_hook(margen_load_controls* controls);

MARGEN_API uint64_t margen_load_controls_request_count(const margen_load_controls* controls);
MARGEN_API uint64_t margen_load_controls_byte_count(const margen_load_controls* controls);
/* The number of entries in the log, read now; the entry functions read this snapshot. */
MARGEN_API size_t margen_load_controls_log_count(margen_load_controls* controls);
MARGEN_API size_t margen_load_controls_log_url(const margen_load_controls* controls, size_t index, char* destination, size_t capacity);
MARGEN_API margen_load_kind margen_load_controls_log_kind(const margen_load_controls* controls, size_t index);
/* True if a response came; then status, bytes and from_cache describe it, else error_kind and message say why not. */
MARGEN_API bool margen_load_controls_log_loaded(const margen_load_controls* controls, size_t index);
MARGEN_API uint16_t margen_load_controls_log_status(const margen_load_controls* controls, size_t index);
MARGEN_API uint64_t margen_load_controls_log_bytes(const margen_load_controls* controls, size_t index);
MARGEN_API bool margen_load_controls_log_from_cache(const margen_load_controls* controls, size_t index);
MARGEN_API margen_load_error_kind margen_load_controls_log_error_kind(const margen_load_controls* controls, size_t index);
MARGEN_API size_t margen_load_controls_log_message(const margen_load_controls* controls, size_t index, char* destination, size_t capacity);

/* ==== Caches and recordings ================================================================================= */

/* A response cache that controls can share; max_bytes bounds the kept bodies (0: no bound). */
MARGEN_API margen_load_cache* margen_load_cache_new(uint64_t max_bytes);
MARGEN_API margen_load_cache* margen_load_cache_retain(margen_load_cache* cache);
MARGEN_API void margen_load_cache_release(margen_load_cache* cache);
MARGEN_API size_t margen_load_cache_count(const margen_load_cache* cache);
MARGEN_API void margen_load_cache_clear(margen_load_cache* cache);

MARGEN_API margen_load_recording* margen_load_recording_new(void);
MARGEN_API margen_load_recording* margen_load_recording_retain(margen_load_recording* recording);
MARGEN_API void margen_load_recording_release(margen_load_recording* recording);
MARGEN_API size_t margen_load_recording_count(const margen_load_recording* recording);
/* The recording as bytes (a versioned format for the host to keep), copied as by every copy function. */
MARGEN_API size_t margen_load_recording_save(const margen_load_recording* recording, uint8_t* destination, size_t capacity);
/* Reads bytes written by margen_load_recording_save; MARGEN_DATA_ERROR for bytes that are not a recording. */
MARGEN_API margen_status margen_load_recording_load(const uint8_t* bytes, size_t length, margen_load_recording** result);
/* A hook that answers from the recording and refuses what it does not hold (MARGEN_LOAD_ERROR_NOT_FOUND). */
MARGEN_API margen_load_hook* margen_load_recording_replay(margen_load_recording* recording);

/* ==== The requests of a document ============================================================================ */

/*
 * The engine's side: a loader keeps the requests of one document and applies each answer on the document thread
 * when it is polled. A host normally never calls these: the Load engine of a window does. They are here for engine
 * code and for tests.
 */

/* Called once per request with its outcome (borrowed for the call): the answer, or MARGEN_LOAD_ERROR_CANCELLED when
 * the request was cancelled or the loader released first. */
typedef void (*margen_loader_done_fn)(void* context, const margen_load_outcome* outcome);
/* Called from the thread that answered, when an answer arrives: a run loop schedules margen_loader_poll with it. */
typedef void (*margen_loader_wake_fn)(void* context);

/* A loader for hook (retained); NULL makes one that refuses every request, saying how to give a hook. */
MARGEN_API margen_loader* margen_loader_new(margen_load_hook* hook);
/* Releases the loader; its waiting requests end with MARGEN_LOAD_ERROR_CANCELLED. */
MARGEN_API void margen_loader_release(margen_loader* loader);
/* Asks the hook for request; done(context, outcome) runs inside a later margen_loader_poll, never inside this call.
 * Returns the request's number, for margen_loader_cancel. */
MARGEN_API uint64_t margen_loader_start(margen_loader* loader, const margen_load_request* request, margen_loader_done_fn done, void* context);
/* Ends request id now with MARGEN_LOAD_ERROR_CANCELLED. False if it already finished. */
MARGEN_API bool margen_loader_cancel(margen_loader* loader, uint64_t id);
/* Lets the hook work and applies the answers that arrived. Returns how many were applied. */
MARGEN_API size_t margen_loader_poll(margen_loader* loader);
/* Requests still waiting. */
MARGEN_API size_t margen_loader_pending(const margen_loader* loader);
/* Polls until no request waits or timeout_ms passes (UINT64_MAX: no time limit). True if none waits. */
MARGEN_API bool margen_loader_wait(margen_loader* loader, uint64_t timeout_ms);
/* Calls wake(context) from the answering thread whenever an answer arrives; NULL stops it. */
MARGEN_API void margen_loader_set_wake(margen_loader* loader, margen_loader_wake_fn wake, void* context);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_LOADER_H */
