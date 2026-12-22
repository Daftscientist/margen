/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors
 *
 * A small test interface implemented with margen/abi_glue.h exactly the way generated bindings are, so the
 * runtime's handles, strings, errors and callbacks can be tested without any engine crate. It is compiled
 * into a separate library that only this crate's tests link.
 *
 * Two interfaces, in the shape of WebIDL's:
 *
 *     interface TestRoot { };                          the root of the tree (like EventTarget)
 *     interface TestObject : TestRoot {                C++ puts TestRoot at a non-zero offset inside it
 *         constructor(DOMString name);
 *         attribute DOMString name;                    throws for an empty name or whitespace
 *         attribute DOMString? nickname;
 *         sequence<DOMString> nameParts();             the name split at '-'
 *         undefined setCallback(TestCallback callback);
 *         undefined fire(long value);                  throws NotFoundError without a callback
 *     };
 *     callback TestCallback = undefined (TestObject object, long value);
 */
#ifndef MARGEN_TEST_FIXTURE_H
#define MARGEN_TEST_FIXTURE_H

#include <margen/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct margen_test_root margen_test_root;
typedef struct margen_test_object margen_test_object;

MARGEN_API margen_test_root* margen_test_root_retain(margen_test_root* root);
MARGEN_API void margen_test_root_release(margen_test_root* root);
MARGEN_API void margen_test_root_release_later(margen_test_root* root);
MARGEN_API margen_test_object* margen_test_object_retain(margen_test_object* object);
MARGEN_API void margen_test_object_release(margen_test_object* object);
MARGEN_API void margen_test_object_release_later(margen_test_object* object);

/* Upcast: free, the same reference. */
static inline margen_test_root* margen_test_object_as_test_root(margen_test_object* object)
{
    return (margen_test_root*)object;
}

/* Checked downcast: the same reference, or NULL if the root is not a TestObject. */
MARGEN_API margen_test_object* margen_test_object_downcast(margen_test_root* root);

/* A plain TestRoot that is not a TestObject. */
MARGEN_API margen_test_root* margen_test_root_new(void);

MARGEN_API margen_status margen_test_object_new(margen_str name, margen_test_object** result);
MARGEN_API margen_string margen_test_object_name(margen_test_object* self);
MARGEN_API margen_status margen_test_object_set_name(margen_test_object* self, margen_str name);
MARGEN_API margen_string margen_test_object_nickname(margen_test_object* self);
MARGEN_API margen_status margen_test_object_set_nickname(margen_test_object* self, margen_str nickname);
MARGEN_API margen_status margen_test_object_name_parts(margen_test_object* self, margen_string_array* result);

/* Joins strings with '-'; a test of margen_str_slice. */
MARGEN_API margen_string margen_test_join(margen_str_slice parts);

/* A new reference to the same object (glue's `share` path). */
MARGEN_API margen_test_object* margen_test_object_self(margen_test_object* self);

typedef void (*margen_test_callback_fn)(void* user_data, margen_test_object* object, int32_t value);
typedef struct margen_test_callback {
    margen_test_callback_fn invoke;
    void* user_data;
    margen_free_fn free_user_data;
} margen_test_callback;

/* Replaces the object's callback; the old one's user data is freed once nothing uses it. */
MARGEN_API void margen_test_object_set_callback(margen_test_object* self, margen_test_callback callback);
MARGEN_API void margen_test_object_clear_callback(margen_test_object* self);
MARGEN_API margen_status margen_test_object_fire(margen_test_object* self, int32_t value);

/* Introspection for the tests. */
MARGEN_API uint32_t margen_test_root_ref_count(margen_test_root* root);
MARGEN_API size_t margen_test_live_objects(void);
/* True if the handle is the address of the TestRoot part and that differs from the TestObject's address. */
MARGEN_API bool margen_test_object_handle_is_root_address(margen_test_object* self);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MARGEN_TEST_FIXTURE_H */
