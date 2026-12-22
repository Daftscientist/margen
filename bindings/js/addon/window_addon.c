/*
 * The Window for the Node addon: margen/window.h, by hand (the generated dom_addon.c covers the web API). Node is not
 * one of the supported languages yet (docs/BINDINGS.md, section 20); this keeps it on the same API as Bun.
 *
 *   windowNew(init)                  init: { html, contentType, baseURL, width, height, devicePixelRatio, mediaType,
 *                                            colorScheme, engines: [number, ...] }; returns the window's handle
 *   windowDocument(window)           a new reference to the window's document
 *   windowInnerWidth(window), windowInnerHeight(window), windowDevicePixelRatio(window)
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "node_runtime.h"

#include <margen/window.h>

/* A member of the init object: a string or nothing. */
static bool init_string(napi_env env, margen_arena* arena, napi_value init, const char* name, margen_str* out)
{
    napi_value value;
    bool present;
    if (!margen_js_field(env, init, name, &value, &present))
        return false;
    return margen_js_nullable_str(env, arena, value, out);
}

static bool init_number(napi_env env, napi_value init, const char* name, double* out)
{
    napi_value value;
    bool present;
    if (!margen_js_field(env, init, name, &value, &present))
        return false;
    if (!present)
        return true;
    if (napi_get_value_double(env, value, out) != napi_ok)
        return margen_js_throw_type_error(env, "a window's size and device pixel ratio are numbers");
    return true;
}

static napi_value js_window_new(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    margen_arena arena = { 0 };
    margen_window_init init;
    margen_window* window = NULL;
    margen_engine engines[8];
    double width, height;
    margen_window_init_default(&init);
    width = init.width;
    height = init.height;
    TRY(margen_js_args(env, info, args));
    TRY(init_string(env, &arena, args[0], "html", &init.html));
    TRY(init_string(env, &arena, args[0], "contentType", &init.content_type));
    TRY(init_string(env, &arena, args[0], "baseURL", &init.base_url));
    TRY(init_string(env, &arena, args[0], "mediaType", &init.media_type));
    TRY(init_string(env, &arena, args[0], "colorScheme", &init.color_scheme));
    TRY(init_number(env, args[0], "width", &width));
    TRY(init_number(env, args[0], "height", &height));
    TRY(init_number(env, args[0], "devicePixelRatio", &init.device_pixel_ratio));
    init.width = (uint32_t)width;
    init.height = (uint32_t)height;
    {
        napi_value list;
        bool present;
        uint32_t count = 0;
        TRY(margen_js_field(env, args[0], "engines", &list, &present));
        if (present)
            TRY(napi_get_array_length(env, list, &count) == napi_ok && count <= 8);
        for (uint32_t i = 0; i < count; i++) {
            napi_value item;
            TRY(napi_get_element(env, list, i, &item) == napi_ok && napi_get_value_int32(env, item, &engines[i]) == napi_ok);
        }
        init.engines = engines;
        init.engine_count = count;
    }
    TRY(margen_js_check(env, margen_window_new(&init, &window)));
    result = margen_js_wrap_handle(env, window, (void (*)(void*))margen_window_release);
done:
    margen_arena_free(&arena);
    return result;
}

static napi_value js_window_document(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    void* window;
    TRY(margen_js_args(env, info, args));
    TRY(margen_js_handle(env, args[0], &window));
    result = margen_js_wrap_handle(env, margen_window_document((margen_window*)window), (void (*)(void*))margen_document_release);
done:
    return result;
}

static napi_value js_window_inner_width(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    void* window;
    TRY(margen_js_args(env, info, args));
    TRY(margen_js_handle(env, args[0], &window));
    result = margen_js_u32(env, margen_window_inner_width((margen_window*)window));
done:
    return result;
}

static napi_value js_window_inner_height(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    void* window;
    TRY(margen_js_args(env, info, args));
    TRY(margen_js_handle(env, args[0], &window));
    result = margen_js_u32(env, margen_window_inner_height((margen_window*)window));
done:
    return result;
}

static napi_value js_window_device_pixel_ratio(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    void* window;
    TRY(margen_js_args(env, info, args));
    TRY(margen_js_handle(env, args[0], &window));
    napi_create_double(env, margen_window_device_pixel_ratio((margen_window*)window), &result);
done:
    return result;
}

bool margen_js_register_window(napi_env env, napi_value exports)
{
    return margen_js_export(env, exports, "windowNew", js_window_new)
        && margen_js_export(env, exports, "windowDocument", js_window_document)
        && margen_js_export(env, exports, "windowInnerWidth", js_window_inner_width)
        && margen_js_export(env, exports, "windowInnerHeight", js_window_inner_height)
        && margen_js_export(env, exports, "windowDevicePixelRatio", js_window_device_pixel_ratio);
}
