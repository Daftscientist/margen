/*
 * The entry point of the Node addon: Node calls napi_register_module_v1 when the addon is loaded.
 *
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#include "node_runtime.h"

/* The ABI version these bindings were written for (docs/BINDINGS.md, section 19). */
#define MARGEN_NODE_ABI_VERSION 1

MARGEN_JS_EXPORT napi_value napi_register_module_v1(napi_env env, napi_value exports);
MARGEN_JS_EXPORT int32_t node_api_module_get_api_version_v1(void);

int32_t node_api_module_get_api_version_v1(void) { return 8; }

napi_value napi_register_module_v1(napi_env env, napi_value exports)
{
    if (margen_abi_version() != MARGEN_NODE_ABI_VERSION) {
        napi_throw_error(env, NULL, "the Margen library speaks a different version of the C ABI than these bindings");
        return NULL;
    }
    if (!margen_init()) {
        napi_throw_error(env, NULL, "the Margen engine could not start: another thread of the process is its document thread (docs/BINDINGS.md, section 18)");
        return NULL;
    }
    if (!margen_js_begin_thread(env) || !margen_js_register_runtime(env, exports)
        || !margen_js_register_dom(env, exports) || !margen_js_register_window(env, exports))
        return NULL;
    return exports;
}
