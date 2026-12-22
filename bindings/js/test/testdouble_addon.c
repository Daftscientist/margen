/*
 * TEST SUPPORT. Not shipped.
 *
 * A second, tiny addon that only the tests load. It reads the library's test counters (margen_testing_*, which the real
 * library and the C test double both have), so a test can tell that objects and strings are not leaked, and it releases
 * a handle from a second thread, which JavaScript cannot do.
 */

#include "node_runtime.h"

#include <pthread.h>

#include <margen/dom.h>
#include <margen/testdouble.h>

static napi_value counter(napi_env env, int32_t value)
{
    napi_value result = NULL;
    napi_create_int32(env, value, &result);
    return result;
}

static napi_value js_live_objects(napi_env env, napi_callback_info info) { (void)info; return counter(env, margen_testing_live_objects()); }
static napi_value js_live_strings(napi_env env, napi_callback_info info) { (void)info; return counter(env, margen_testing_live_strings()); }
static napi_value js_pending_releases(napi_env env, napi_callback_info info) { (void)info; return counter(env, margen_testing_pending_releases()); }
static napi_value js_wrong_thread_calls(napi_env env, napi_callback_info info) { (void)info; return counter(env, margen_testing_wrong_thread_calls()); }

static void* release_on_this_thread(void* handle)
{
    margen_js_release_handle(handle, (void (*)(void*))margen_event_target_release);
    return NULL;
}

/* releaseFromOtherThread(handle): takes an extra reference and drops it on a new thread, as a finalizer running on a
 * thread of a pool would. The release runs at once, through the library's hand-over, and is not queued. */
static napi_value js_release_from_other_thread(napi_env env, napi_callback_info info)
{
    napi_value args[MARGEN_JS_MAX_ARGS];
    napi_value result = NULL;
    void* handle;
    pthread_t thread;
    TRY(margen_js_args(env, info, args));
    TRY(margen_js_handle(env, args[0], &handle));
    margen_event_target_retain((margen_event_target*)handle);
    if (pthread_create(&thread, NULL, release_on_this_thread, handle) != 0) {
        napi_throw_error(env, NULL, "could not start a thread");
        goto done;
    }
    pthread_join(thread, NULL);
    result = margen_js_undefined(env);
done:
    return result;
}

MARGEN_JS_EXPORT napi_value napi_register_module_v1(napi_env env, napi_value exports);
MARGEN_JS_EXPORT int32_t node_api_module_get_api_version_v1(void);

int32_t node_api_module_get_api_version_v1(void) { return 8; }

napi_value napi_register_module_v1(napi_env env, napi_value exports)
{
    margen_testing_enable();
    if (!margen_js_begin_thread(env)
        || !margen_js_export(env, exports, "liveObjects", js_live_objects)
        || !margen_js_export(env, exports, "liveStrings", js_live_strings)
        || !margen_js_export(env, exports, "pendingReleases", js_pending_releases)
        || !margen_js_export(env, exports, "wrongThreadCalls", js_wrong_thread_calls)
        || !margen_js_export(env, exports, "releaseFromOtherThread", js_release_from_other_thread))
        return NULL;
    return exports;
}
