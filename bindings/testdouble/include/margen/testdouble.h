/*
 * TEST DOUBLE. Not shipped.
 *
 * Functions a language test uses to look at what the library did. The margen_testdouble_* ones exist only here; the
 * margen_testing_* ones are also in the real library.
 *
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#ifndef MARGEN_TESTDOUBLE_H
#define MARGEN_TESTDOUBLE_H

#include "runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Objects (nodes, events, listeners, token lists) that have been created and not yet destroyed. */
MARGEN_API int32_t margen_testdouble_live_objects(void);

/* Handles queued by margen_release_later that margen_drain_release_queue has not run yet. */
MARGEN_API int32_t margen_testdouble_pending_releases(void);

/* Strings handed out and not yet given back to margen_string_free. */
MARGEN_API int32_t margen_testdouble_live_strings(void);

/* The thread that makes the first API call is "the document thread" (docs/BINDINGS.md, section 18). Returns 1 when the
 * calling thread is the document thread. */
MARGEN_API int32_t margen_testdouble_on_document_thread(void);

/* Number of API calls (other than release_later and drain) made from a thread other than the document thread. */
MARGEN_API int32_t margen_testdouble_wrong_thread_calls(void);

/* The test support functions of the real library (margen/abi.h, "Test support"), with the same meaning, so that one
 * language test reads the counters of either library. The test double always counts; margen_testing_enable does
 * nothing. */
MARGEN_API void margen_testing_enable(void);
MARGEN_API int32_t margen_testing_live_objects(void);
MARGEN_API int32_t margen_testing_live_strings(void);
MARGEN_API int32_t margen_testing_pending_releases(void);
MARGEN_API int32_t margen_testing_wrong_thread_calls(void);
MARGEN_API int32_t margen_testing_handed_over_calls(void);
MARGEN_API int32_t margen_testing_callbacks_on_caller(void);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_TESTDOUBLE_H */
