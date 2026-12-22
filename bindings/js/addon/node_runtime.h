/*
 * The hand-written half of the Node addon: what every generated Node-API function uses to move values between
 * JavaScript and Margen's C ABI (docs/BINDINGS.md). The generated half is dom_addon.c, written by
 * bindings/templates/render.py from the templates in bindings/templates/node.
 *
 * Conventions of the generated functions:
 *   - Each takes its arguments as plain JavaScript values, the object's handle first, and returns the result as a
 *     JavaScript value. A failing call throws; the helpers below leave the exception pending and return false, and
 *     the generated code then returns at once (the TRY macro).
 *   - A handle is a Node-API "external" that owns one reference to a Margen object and releases it when the
 *     JavaScript garbage collector drops it.
 *
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#ifndef MARGEN_NODE_RUNTIME_H
#define MARGEN_NODE_RUNTIME_H

#include "napi_compat.h"

#include <margen/runtime.h>

#ifdef _WIN32
#  define MARGEN_JS_EXPORT __declspec(dllexport)
#else
#  define MARGEN_JS_EXPORT __attribute__((visibility("default")))
#endif

/* The most arguments a generated function reads (the handle of the object counts as one). */
#define MARGEN_JS_MAX_ARGS 16

/* Runs a conversion; when it fails, an exception is already pending, so return from the function. */
#define TRY(expression) \
    do { \
        if (!(expression)) { \
            result = NULL; \
            goto done; \
        } \
    } while (0)

/* Memory that lives until the end of one call: converted strings and the structs that hold them. */
typedef struct margen_arena {
    void** items;
    size_t count;
    size_t capacity;
} margen_arena;

/* Returns zeroed memory, or NULL after throwing an out-of-memory error. */
void* margen_arena_alloc(napi_env env, margen_arena* arena, size_t size);
void margen_arena_free(margen_arena* arena);

/* Reads the arguments of a call into args[0 .. MARGEN_JS_MAX_ARGS); missing ones are undefined. */
bool margen_js_args(napi_env env, napi_callback_info info, napi_value* args);

bool margen_js_is_nullish(napi_env env, napi_value value);

/* Arguments. Strings are converted like WebIDL's DOMString: any value is turned into text (a symbol throws a
 * TypeError). The nullable form turns null and undefined into a null string. */
bool margen_js_str(napi_env env, margen_arena* arena, napi_value value, margen_str* out);
bool margen_js_nullable_str(napi_env env, margen_arena* arena, napi_value value, margen_str* out);
bool margen_js_str_slice(napi_env env, margen_arena* arena, napi_value array, margen_str_slice* out);
bool margen_js_to_bool(napi_env env, napi_value value, bool* out);
bool margen_js_to_u32(napi_env env, napi_value value, uint32_t* out);
/* A handle argument: an external made by margen_js_wrap_handle. The nullable form accepts null and undefined. */
bool margen_js_handle(napi_env env, napi_value value, void** out);
bool margen_js_nullable_handle(napi_env env, napi_value value, void** out);
/* Reads an optional property of an object; *present is false when it is undefined. */
bool margen_js_field(napi_env env, napi_value object, const char* name, napi_value* out, bool* present);
bool margen_js_throw_type_error(napi_env env, const char* message);

/* Results. */
napi_value margen_js_undefined(napi_env env);
napi_value margen_js_bool(napi_env env, bool value);
napi_value margen_js_u32(napi_env env, uint32_t value);
/* Converts and frees an owned string. A null string becomes null when `nullable`, else the empty string. */
napi_value margen_js_take_string(napi_env env, margen_string value, bool nullable);
/* Wraps a handle that carries one reference (the new reference is the caller's to give away): a NULL handle becomes
 * null. `release` is called when the JavaScript object is collected, on whichever thread collects it (the library hands
 * the release to the engine's thread). */
napi_value margen_js_wrap_handle(napi_env env, void* handle, void (*release)(void*));
/* Drops one reference now, on any thread: the library hands the release to the engine's thread. */
void margen_js_release_handle(void* handle, void (*release)(void*));
/* Turns a failing status into a thrown JavaScript error (built by the function given to setErrorFactory). Returns
 * true when status is MARGEN_OK. Call it straight after the failing call: the message is that thread's last error. */
bool margen_js_check(napi_env env, margen_status status);

/* Callbacks (docs/BINDINGS.md, section 8): a JavaScript function that the engine calls through a C function pointer
 * and a user-data pointer. */
typedef struct margen_js_callback margen_js_callback;
bool margen_js_callback_create(napi_env env, napi_value function, margen_js_callback** out);
/* Passed as the `free_user_data` of every callback: drops the function. */
void margen_js_callback_free(void* user_data);
napi_env margen_js_callback_env(const margen_js_callback* callback);
/* Open a handle scope around the arguments a trampoline creates, call, close it. */
bool margen_js_callback_begin(margen_js_callback* callback, napi_handle_scope* scope);
void margen_js_callback_call(margen_js_callback* callback, size_t argc, const napi_value* argv);
void margen_js_callback_end(margen_js_callback* callback, napi_handle_scope scope);

/* Registers a native function as a property of exports. */
bool margen_js_export(napi_env env, napi_value exports, const char* name, napi_callback function);

/* Sets up this JavaScript thread's copy of the addon (the main thread, or a worker thread: each has an environment of
 * its own). The library is shared and takes calls from every one of them. */
bool margen_js_begin_thread(napi_env env);
/* Registers setErrorFactory, drainReleaseQueue, abiVersion and sameObject. */
bool margen_js_register_runtime(napi_env env, napi_value exports);

/* Defined in the generated file: registers every function of one group (`dom`, ...). */
bool margen_js_register_dom(napi_env env, napi_value exports);

/* The Window (window_addon.c). */
bool margen_js_register_window(napi_env env, napi_value exports);

#endif /* MARGEN_NODE_RUNTIME_H */
