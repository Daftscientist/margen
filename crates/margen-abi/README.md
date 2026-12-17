# margen-abi

The runtime that every Margen C binding is built on: how objects, strings, errors, callbacks and threads cross the C boundary, defined once so that every crate's web APIs work the same way. It also has the Rust side of each piece.

## What it is

Margen has no JavaScript engine. Instead, the web APIs (DOM, CSSOM, events, observers) are exported as plain C functions generated from WebKit's WebIDL, one header per group of interfaces, each exported by the crate that implements it. Those generated functions all share a handful of conventions: an object is a reference-counted handle, a string is UTF-8 with a length, a failure is a status code plus a message, a callback is a function pointer with user data. This crate is where those conventions live.

It has three parts:

| Part | For | File |
|---|---|---|
| The C header | Everyone who calls Margen from C or binds it from another language | [include/margen/abi.h](include/margen/abi.h) |
| The C++ glue header | The code (generated or hand-written) that implements C functions on top of WebKit's C++ | [include/margen/abi_glue.h](include/margen/abi_glue.h) |
| The Rust crate | Rust bindings generated on top of the C functions | [src/](src/) |

It names no type of any other crate: no `Node`, no `Document`. Any crate can depend on it, and it depends only on [`margen-wtf`](../margen-wtf/README.md) (for `WTF::String` and `RefCounted`).

The full design of the bindings, with the reasons behind each rule, is `docs/BINDINGS.md` (on the bindings generator's branch until it merges). This README describes what this crate implements.

## The C API

Everything is in [include/margen/abi.h](include/margen/abi.h), which is plain C99, compiles as C++, and is commented for people reading it.

| Area | What you get |
|---|---|
| Version | `MARGEN_ABI_VERSION` and `margen_abi_version()`. Check once at start-up that they agree. |
| Linkage | `MARGEN_API` on every exported function. |
| Strings | `margen_str` (borrowed, in) and `margen_string` (owned, out, free with `margen_string_free`); `margen_str_slice` and `margen_string_array` for lists. Null (`data == NULL`) is not the same as empty. Invalid UTF-8 going in becomes U+FFFD; strings coming out are always valid UTF-8 and NUL-terminated. |
| Errors | `margen_status` and the codes: `MARGEN_OK`, the `DOMException` legacy codes (1 to 25, the numbers browsers use), the names without a legacy code (100 to 109), `MARGEN_TYPE_ERROR` and `MARGEN_RANGE_ERROR` (200, 201), `MARGEN_OUT_OF_MEMORY_ERROR` (300). After a failure, `margen_last_error_code()`, `margen_last_error_name()` and `margen_last_error_message()` describe it, per thread. `margen_status_name()` and `margen_status_from_name()` convert between codes and names. |
| Optional values | `margen_optional_bool`, `margen_optional_i32`, `margen_optional_f64` and the other widths, for nullable numbers and booleans. |
| Handles | The convention (documented in the header): each interface is an opaque type with `_retain`, `_release` and `_release_later`. Every returned handle is a new reference; every handle passed in is borrowed. |
| Callbacks | The convention: a struct `{ invoke, user_data, free_user_data }`, where `free_user_data` runs exactly once, on the document thread, when the engine no longer needs the callback. |
| Threads | `margen_init_document_thread()` makes the calling thread the document thread (every engine call, release and callback happens on it); `margen_is_document_thread()`; `margen_release_later()` queues a release from any thread and `margen_drain_release_queue()` runs the queue on the document thread. |

A C caller's view, using a generated function:

```c
#include <margen/dom.h>   /* generated; includes margen/abi.h */

margen_init_document_thread();
if (margen_abi_version() != MARGEN_ABI_VERSION) abort();

margen_element* div = NULL;
margen_status status = margen_document_create_element(document, margen_str_from_cstr("div"), NULL, &div);
if (status != MARGEN_OK) {
    margen_string message = margen_last_error_message();
    fprintf(stderr, "createElement failed: %s\n", message.data);
    margen_string_free(message);
} else {
    margen_string tag = margen_element_tag_name(div);   /* owned: free it */
    puts(tag.data);
    margen_string_free(tag);
    margen_element_release(div);                         /* owned: release it */
}
```

## The C++ glue header

[include/margen/abi_glue.h](include/margen/abi_glue.h), in namespace `margen::abi`, is what the C functions are written with. It is included after `config.h`, like every WebKit header.

| Item | What it does |
|---|---|
| `toString(margen_str)`, `toAtomString`, `toStringVector` | Borrowed C strings to `WTF::String` (null stays null, invalid UTF-8 becomes U+FFFD). |
| `toOwned(const String&)`, `toOwnedArray` | `WTF::String` to an owned `margen_string` (unpaired surrogates become U+FFFD). |
| `setLastError(status, message)` | Record a failure; returns the status so glue can `return setLastError(...)`. |
| `MARGEN_DECLARE_HANDLE(handle, Class, RootClass)` | Says which C++ class a handle type stands for and which class is the root of its inheritance tree. |
| `MARGEN_DEFINE_RETAIN_RELEASE(handle)` | Defines `<handle>_retain`, `<handle>_release` and `<handle>_release_later`. |
| `unwrap(handle)`, `unwrapNullable` | Handle to C++ object (borrowed). |
| `adopt<Handle>(Ref<T>&&)`, `adopt<Handle>(RefPtr<T>&&)` | Hand a C++ reference to the caller as a handle. |
| `share<Handle>(T*)`, `share<Handle>(T&)` | Give the caller a new reference to an object it does not own yet. |
| `toHandle<Handle>(T&)`, `upcast<To>(from)` | The handle of an object without touching the count; an upcast between handle types. |
| `Callback<Struct>` | A reference-counted holder for a C callback struct: call it with `(*callback)(arguments...)`; it frees the user data when the last reference goes. |
| `UserData` | Just the user data and its free function, for glue that builds its own callback class (an `EventListener`). |
| `MARGEN_ASSERT_DOCUMENT_THREAD()` | Debug check that the caller is on the document thread. |

A handle is the address of the object's **root** class part (`EventTarget` for every node), whatever interface it is typed as. In C++ a class with several base classes can have its parts at different addresses, so this rule is what makes C upcasts plain pointer casts and makes `unwrap` an exact `static_cast`. The test fixture checks it with a class whose root part is not at offset 0.

How glue for one attribute and one operation looks:

```cpp
#include "config.h"
#include <margen/abi_glue.h>
#include "Element.h"

MARGEN_DECLARE_HANDLE(margen_element, WebCore::Element, WebCore::EventTarget)
MARGEN_DEFINE_RETAIN_RELEASE(margen_element)

extern "C" margen_string margen_element_id(margen_element* self)
{
    return margen::abi::toOwned(margen::abi::unwrap(self).getIdAttribute());
}

extern "C" margen_status margen_element_closest(margen_element* self, margen_str selectors, margen_element** result)
{
    auto found = margen::abi::unwrap(self).closest(margen::abi::toString(selectors));
    if (found.hasException())
        return margen::abi::setLastError(statusFor(found.exception()), found.exception().message());
    *result = margen::abi::share<margen_element>(found.releaseReturnValue());
    return MARGEN_OK;
}
```

(`statusFor`, the mapping from WebCore's `ExceptionCode` to a status, belongs to the crate that owns WebCore's exception types; this crate cannot name them. `margen_status_from_name` covers it by name.)

## The Rust API

Everything is in [src/](src/); the raw declarations of the header are in [src/sys.rs](src/sys.rs).

| Item | What it does |
|---|---|
| `Handle<I>`, `Interface` | One reference to an engine object. `Drop` releases, `Clone` retains, `==` and `Hash` use identity, `cast` changes interface without changing the count. Neither `Send` nor `Sync`, so the threading rule is checked by the compiler. A generated binding implements `Interface` for each WebIDL interface. |
| `Str`, `StrSlice`, `with_str_slice` | Borrowed strings and string lists to pass in; `Str::NULL` for null. |
| `OwnedString`, `StringArray` | Owned results that free themselves; `as_str`, `into_string`, `into_option`, `to_vec`. |
| `check(status)`, `DomException`, `ErrorCode` | `Result<(), DomException>` for a status; the exception carries code, name and message. |
| `callback::into_user_data`, `callback::call`, `callback::free_user_data` | Turn a closure into `user_data` and `free_user_data`, and call it from a C trampoline. A panic aborts the process with a message instead of unwinding into C++. |
| `init_document_thread`, `is_document_thread`, `release_later`, `drain_release_queue` | The document thread and the release queue. |
| `ABI_VERSION`, `abi_version`, `check_abi_version` | The version check. |

```rust
let mut raw = std::ptr::null_mut();
margen_abi::check(unsafe { margen_test_object_new(margen_abi::Str::new("name"), &mut raw) })?;
let object: margen_abi::Handle<TestObjectInterface> = unsafe { margen_abi::Handle::from_owned(raw) }.unwrap();
```

[tests/common/mod.rs](tests/common/mod.rs) has a complete small binding written this way.

## Using it from another crate

A crate that exports C functions:

```toml
[dependencies]
margen-abi = { path = "../margen-abi" }
```

and in its `build.rs`, next to its other native dependencies:

```rust
margen_build::Native::new().root(&native).dep("margen_abi").dep("margen_wtf").configure(&mut build);
build.include(std::env::var("DEP_MARGEN_ABI_INCLUDE").unwrap());
```

`DEP_MARGEN_ABI_INCLUDE` is the directory holding `margen/abi.h` and `margen/abi_glue.h`; `DEP_MARGEN_ABI_ROOTS` carries WTF's native roots on.

## Decisions

The bindings design left these points open or placed them differently; this crate settles them as follows. They are meant for the "Runtime" section of `docs/BINDINGS.md`.

- **Its own crate, its own header.** The design put the runtime in `margen/runtime.h`, exported by `domtree`. It is `margen/abi.h` in this crate instead, so that the runtime has no DOM in it and every exporting crate (including any below `domtree`) can use it. Group headers include `<margen/abi.h>`.
- **The document thread is WebKit's main thread.** `margen_init_document_thread()` designates it (it runs WTF's `initializeMainThread`); the first thread to call it wins, and later calls from other threads return false. In a program that also uses the Margen crates' Rust APIs, WebKit's main thread is the process's engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)), which those APIs start: the document thread is then that thread, reached with `margen_wtf::engine::run`, and no other thread can become it.
- **Typed release from any thread.** Besides the untyped `margen_release_later(handle, release)`, every handle type gets `margen_<interface>_release_later(handle)`, so other languages need no function-pointer casts.
- **NULL is allowed in release and retain** (release does nothing, retain returns NULL), like `free(NULL)`.
- **Names for the codes without a legacy number**: `MARGEN_ENCODING_ERROR` (100) to `MARGEN_NOT_ALLOWED_ERROR` (109), in the order the design lists them, and `OutOfMemoryError` as the name of 300.
- **Additions to the error API:** `margen_last_error_code()` (the status of the last failure), `margen_status_name()` / `margen_status_from_name()`, and `margen_set_last_error()` for code outside the engine (host adapters) that implements Margen-style functions.
- **Out of memory while building a result string crashes**, as WebKit does everywhere; `MARGEN_OUT_OF_MEMORY_ERROR` is for failures the engine reports as recoverable.
- **Owned strings and arrays are allocated with `malloc`**, so `margen_string_free` works whichever crate produced the string.
- **The Rust closure in a callback is called as `&F`** (shared), because a callback may re-enter and run again before it returns; closures that mutate use `Cell` or `RefCell`.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../margen-wtf/README.md) |
| Build | [`margen-build`](../margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). |

## Build and test

```bash
cargo test -p margen-abi
```

or remotely, `scripts/margen-build margen-abi`. Setup is in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup).

The runtime is one C++ file, [cxx/abi.cpp](cxx/abi.cpp). The tests need an engine object to count references on, so the crate has a small test interface, [tests/fixture/](tests/fixture/fixture.h), written with the glue header exactly as generated glue is. It is compiled into a separate library that only the tests link.

| Tests | What they check |
|---|---|
| [tests/refcount.rs](tests/refcount.rs) | New references, retain and release, identity, the root-address rule, upcasts and checked downcasts |
| [tests/strings.rs](tests/strings.rs) | UTF-8 round trips, embedded NUL, invalid input, null versus empty, NUL termination, string arrays and slices |
| [tests/errors.rs](tests/errors.rs) | Status codes, name and message, out parameters left untouched, per-thread last error, every code the same in the header, the library and Rust |
| [tests/callbacks.rs](tests/callbacks.rs) | Arguments, user data freed exactly once (on replace and on destruction), re-entrancy, a panic aborting instead of unwinding |
| [tests/threads.rs](tests/threads.rs) | The document thread, releases queued from other threads |
| [tests/abi_layout.rs](tests/abi_layout.rs) | The version query against the header, type layouts, optional values |
| [tests/c_abi.rs](tests/c_abi.rs) | Runs [tests/c/abi_test.c](tests/c/abi_test.c), the same ground covered from C, compiled as strict C11 with warnings as errors |

## Status

New. Builds and passes its tests on its own. No crate uses it yet; the bindings generator's output will.
