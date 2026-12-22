/*
 * The hand-written half of the Node addon. See node_runtime.h for what each function is for.
 *
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#include "node_runtime.h"

#include <stdlib.h>
#include <string.h>

/* What one JavaScript thread's copy of the addon keeps. Each thread that loads the addon (the main thread, and every
 * worker thread) has its own environment and its own instance; the library underneath is shared by all of them and takes
 * calls from any thread (docs/BINDINGS.md, section 18). */
typedef struct margen_js_instance {
    /* The JavaScript function that turns (status, name, message) into the error to throw; see lib/runtime.js. */
    napi_ref error_factory;
} margen_js_instance;

static margen_js_instance* instance_of(napi_env env)
{
    void* data = NULL;
    if (napi_get_instance_data(env, &data) != napi_ok)
        return NULL;
    return data;
}

static void finalize_instance(napi_env env, void* data, void* hint)
{
    (void)hint;
    margen_js_instance* instance = data;
    if (instance->error_factory)
        napi_delete_reference(env, instance->error_factory);
    free(instance);
}

/* ---------------------------------------------------------------------------------------------------------------------
 * Small helpers
 * ------------------------------------------------------------------------------------------------------------------- */

bool margen_js_throw_type_error(napi_env env, const char* message)
{
    napi_throw_type_error(env, NULL, message);
    return false;
}

static bool throw_out_of_memory(napi_env env)
{
    napi_throw_error(env, NULL, "out of memory");
    return false;
}

void* margen_arena_alloc(napi_env env, margen_arena* arena, size_t size)
{
    if (arena->count == arena->capacity) {
        size_t capacity = arena->capacity ? arena->capacity * 2 : 8;
        void** items = realloc(arena->items, capacity * sizeof *items);
        if (!items) {
            throw_out_of_memory(env);
            return NULL;
        }
        arena->items = items;
        arena->capacity = capacity;
    }
    void* memory = calloc(1, size ? size : 1);
    if (!memory) {
        throw_out_of_memory(env);
        return NULL;
    }
    arena->items[arena->count++] = memory;
    return memory;
}

void margen_arena_free(margen_arena* arena)
{
    for (size_t i = 0; i < arena->count; i++)
        free(arena->items[i]);
    free(arena->items);
    arena->items = NULL;
    arena->count = arena->capacity = 0;
}

bool margen_js_args(napi_env env, napi_callback_info info, napi_value* args)
{
    size_t argc = MARGEN_JS_MAX_ARGS;
    return napi_get_cb_info(env, info, &argc, args, NULL, NULL) == napi_ok;
}

bool margen_js_is_nullish(napi_env env, napi_value value)
{
    napi_valuetype type;
    if (napi_typeof(env, value, &type) != napi_ok)
        return true;
    return type == napi_undefined || type == napi_null;
}

/* ---------------------------------------------------------------------------------------------------------------------
 * Arguments
 * ------------------------------------------------------------------------------------------------------------------- */

bool margen_js_str(napi_env env, margen_arena* arena, napi_value value, margen_str* out)
{
    napi_valuetype type;
    if (napi_typeof(env, value, &type) != napi_ok)
        return false;
    if (type != napi_string && napi_coerce_to_string(env, value, &value) != napi_ok)
        return false;   /* a symbol: the TypeError is already pending */
    size_t length = 0;
    if (napi_get_value_string_utf8(env, value, NULL, 0, &length) != napi_ok)
        return false;
    /* One byte more than the text so that the empty string has an address: a NULL address means null. */
    char* buffer = margen_arena_alloc(env, arena, length + 1);
    if (!buffer)
        return false;
    size_t written = 0;
    if (napi_get_value_string_utf8(env, value, buffer, length + 1, &written) != napi_ok)
        return false;
    out->data = buffer;
    out->len = written;
    return true;
}

bool margen_js_nullable_str(napi_env env, margen_arena* arena, napi_value value, margen_str* out)
{
    if (margen_js_is_nullish(env, value)) {
        out->data = NULL;
        out->len = 0;
        return true;
    }
    return margen_js_str(env, arena, value, out);
}

bool margen_js_str_slice(napi_env env, margen_arena* arena, napi_value array, margen_str_slice* out)
{
    bool is_array = false;
    if (napi_is_array(env, array, &is_array) != napi_ok || !is_array)
        return margen_js_throw_type_error(env, "expected an array of strings");
    uint32_t length = 0;
    if (napi_get_array_length(env, array, &length) != napi_ok)
        return false;
    margen_str* items = margen_arena_alloc(env, arena, length * sizeof *items);
    if (!items)
        return false;
    for (uint32_t i = 0; i < length; i++) {
        napi_value element;
        if (napi_get_element(env, array, i, &element) != napi_ok || !margen_js_str(env, arena, element, &items[i]))
            return false;
    }
    out->items = items;
    out->len = length;
    return true;
}

bool margen_js_to_bool(napi_env env, napi_value value, bool* out)
{
    napi_value coerced;
    return napi_coerce_to_bool(env, value, &coerced) == napi_ok && napi_get_value_bool(env, coerced, out) == napi_ok;
}

bool margen_js_to_u32(napi_env env, napi_value value, uint32_t* out)
{
    napi_value coerced;
    return napi_coerce_to_number(env, value, &coerced) == napi_ok && napi_get_value_uint32(env, coerced, out) == napi_ok;
}

bool margen_js_handle(napi_env env, napi_value value, void** out)
{
    napi_valuetype type;
    if (napi_typeof(env, value, &type) != napi_ok)
        return false;
    if (type != napi_external)
        return margen_js_throw_type_error(env, "expected a Margen object");
    return napi_get_value_external(env, value, out) == napi_ok;
}

bool margen_js_nullable_handle(napi_env env, napi_value value, void** out)
{
    if (margen_js_is_nullish(env, value)) {
        *out = NULL;
        return true;
    }
    return margen_js_handle(env, value, out);
}

bool margen_js_field(napi_env env, napi_value object, const char* name, napi_value* out, bool* present)
{
    if (napi_get_named_property(env, object, name, out) != napi_ok)
        return false;
    napi_valuetype type;
    if (napi_typeof(env, *out, &type) != napi_ok)
        return false;
    *present = type != napi_undefined;
    return true;
}

/* ---------------------------------------------------------------------------------------------------------------------
 * Results
 * ------------------------------------------------------------------------------------------------------------------- */

napi_value margen_js_undefined(napi_env env)
{
    napi_value result = NULL;
    napi_get_undefined(env, &result);
    return result;
}

napi_value margen_js_bool(napi_env env, bool value)
{
    napi_value result = NULL;
    napi_get_boolean(env, value, &result);
    return result;
}

napi_value margen_js_u32(napi_env env, uint32_t value)
{
    napi_value result = NULL;
    napi_create_uint32(env, value, &result);
    return result;
}

napi_value margen_js_take_string(napi_env env, margen_string value, bool nullable)
{
    napi_value result = NULL;
    if (!value.data) {
        if (nullable)
            napi_get_null(env, &result);
        else
            napi_create_string_utf8(env, "", 0, &result);
        return result;
    }
    napi_create_string_utf8(env, value.data, value.len, &result);
    margen_string_free(value);
    return result;
}

void margen_js_release_handle(void* handle, void (*release)(void*))
{
    /* A release is a call like any other: the library hands it to the engine's thread when this is not it. */
    release(handle);
}

static void finalize_handle(napi_env env, void* handle, void* hint)
{
    (void)env;
    margen_js_release_handle(handle, (void (*)(void*))hint);
}

napi_value margen_js_wrap_handle(napi_env env, void* handle, void (*release)(void*))
{
    napi_value result = NULL;
    if (!handle) {
        napi_get_null(env, &result);
        return result;
    }
    if (napi_create_external(env, handle, finalize_handle, (void*)release, &result) != napi_ok) {
        release(handle);   /* nothing owns the reference now */
        return NULL;
    }
    return result;
}

bool margen_js_check(napi_env env, margen_status status)
{
    if (status == MARGEN_OK)
        return true;
    margen_string name = margen_last_error_name();
    margen_string message = margen_last_error_message();
    napi_value args[3] = { NULL, NULL, NULL };
    napi_create_int32(env, status, &args[0]);
    napi_create_string_utf8(env, name.data ? name.data : "", name.data ? name.len : 0, &args[1]);
    napi_create_string_utf8(env, message.data ? message.data : "", message.data ? message.len : 0, &args[2]);
    margen_string_free(name);
    margen_string_free(message);

    napi_value error = NULL;
    napi_value factory = NULL;
    margen_js_instance* instance = instance_of(env);
    if (instance && instance->error_factory && napi_get_reference_value(env, instance->error_factory, &factory) == napi_ok
        && factory) {
        napi_value receiver = margen_js_undefined(env);
        if (napi_call_function(env, receiver, factory, 3, args, &error) == napi_ok && error) {
            napi_throw(env, error);
            return false;
        }
        return false;   /* the factory itself threw: that exception is pending */
    }
    napi_throw_error(env, NULL, "a Margen call failed");
    return false;
}

/* ---------------------------------------------------------------------------------------------------------------------
 * Callbacks
 * ------------------------------------------------------------------------------------------------------------------- */

struct margen_js_callback {
    napi_env env;
    napi_ref function;
};

bool margen_js_callback_create(napi_env env, napi_value function, margen_js_callback** out)
{
    napi_valuetype type;
    if (napi_typeof(env, function, &type) != napi_ok)
        return false;
    if (type != napi_function)
        return margen_js_throw_type_error(env, "expected a function");
    margen_js_callback* callback = calloc(1, sizeof *callback);
    if (!callback)
        return throw_out_of_memory(env);
    callback->env = env;
    if (napi_create_reference(env, function, 1, &callback->function) != napi_ok) {
        free(callback);
        return false;
    }
    *out = callback;
    return true;
}

void margen_js_callback_free(void* user_data)
{
    margen_js_callback* callback = user_data;
    napi_delete_reference(callback->env, callback->function);
    free(callback);
}

napi_env margen_js_callback_env(const margen_js_callback* callback) { return callback->env; }

bool margen_js_callback_begin(margen_js_callback* callback, napi_handle_scope* scope)
{
    return napi_open_handle_scope(callback->env, scope) == napi_ok;
}

void margen_js_callback_call(margen_js_callback* callback, size_t argc, const napi_value* argv)
{
    napi_env env = callback->env;
    napi_value function = NULL;
    if (napi_get_reference_value(env, callback->function, &function) != napi_ok || !function)
        return;
    napi_value receiver = margen_js_undefined(env);
    napi_value ignored;
    napi_call_function(env, receiver, function, argc, argv, &ignored);
    /* The JavaScript side catches what a listener throws and reports it (lib/runtime.js). Should something get
     * through anyway it must not unwind into the engine, so it is dropped here. */
    bool pending = false;
    if (napi_is_exception_pending(env, &pending) == napi_ok && pending) {
        napi_value exception;
        napi_get_and_clear_last_exception(env, &exception);
    }
}

void margen_js_callback_end(margen_js_callback* callback, napi_handle_scope scope)
{
    napi_close_handle_scope(callback->env, scope);
}

/* ---------------------------------------------------------------------------------------------------------------------
 * The module
 * ------------------------------------------------------------------------------------------------------------------- */

bool margen_js_export(napi_env env, napi_value exports, const char* name, napi_callback function)
{
    napi_value value;
    if (napi_create_function(env, name, strlen(name), function, NULL, &value) != napi_ok)
        return false;
    return napi_set_named_property(env, exports, name, value) == napi_ok;
}

/* setErrorFactory(function (status, name, message) { return error; }) */
static napi_value js_set_error_factory(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    if (!margen_js_args(env, info, args))
        return NULL;
    napi_valuetype type;
    if (napi_typeof(env, args[0], &type) != napi_ok)
        return NULL;
    if (type != napi_function) {
        margen_js_throw_type_error(env, "expected a function");
        return NULL;
    }
    margen_js_instance* instance = instance_of(env);
    if (!instance)
        return NULL;
    if (instance->error_factory)
        napi_delete_reference(env, instance->error_factory);
    if (napi_create_reference(env, args[0], 1, &instance->error_factory) != napi_ok)
        return NULL;
    result = margen_js_undefined(env);
    return result;
}

/* drainReleaseQueue(): runs the releases that were queued with margen_release_later. This addon never queues one. */
static napi_value js_drain_release_queue(napi_env env, napi_callback_info info)
{
    (void)info;
    margen_drain_release_queue();
    return margen_js_undefined(env);
}

/* abiVersion(): the library's version of the C ABI. */
static napi_value js_abi_version(napi_env env, napi_callback_info info)
{
    (void)info;
    napi_value result = NULL;
    napi_create_int32(env, margen_abi_version(), &result);
    return result;
}

/* sameObject(a, b): whether two handles name the same engine object. */
static napi_value js_same_object(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    void* a;
    void* b;
    TRY(margen_js_args(env, info, args));
    TRY(margen_js_handle(env, args[0], &a));
    TRY(margen_js_handle(env, args[1], &b));
    result = margen_js_bool(env, a == b);
done:
    return result;
}

bool margen_js_begin_thread(napi_env env)
{
    margen_js_instance* instance = calloc(1, sizeof *instance);
    if (!instance) {
        throw_out_of_memory(env);
        return false;
    }
    if (napi_set_instance_data(env, instance, finalize_instance, NULL) != napi_ok) {
        free(instance);
        napi_throw_error(env, NULL, "Margen's Node addon could not be set up for this thread");
        return false;
    }
    return true;
}

bool margen_js_register_runtime(napi_env env, napi_value exports)
{
    return margen_js_export(env, exports, "setErrorFactory", js_set_error_factory)
        && margen_js_export(env, exports, "drainReleaseQueue", js_drain_release_queue)
        && margen_js_export(env, exports, "abiVersion", js_abi_version)
        && margen_js_export(env, exports, "sameObject", js_same_object);
}
