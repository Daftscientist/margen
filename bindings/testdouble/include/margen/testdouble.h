/*
 * TEST DOUBLE. Not shipped.
 *
 * Functions that exist only in the test double, so a language test can look at what the library did. The real library
 * has nothing like them.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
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

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_TESTDOUBLE_H */
