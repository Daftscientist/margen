# Web APIs as a C ABI: the bindings design

Margen has no JavaScript engine, yet the web APIs (DOM, CSSOM, events, selection, observers, animations; the list is in the [README](../README.md#web-apis-in-any-language)) must be callable from Rust, Python, Go, C#, Swift, Node and anything else that can call C, with the same names and the same behaviour they have in a browser. This document is the design of that layer: how each WebIDL construct becomes a C function, how lifetimes, strings, errors and callbacks work, how the result is split across the crates, and how other languages sit on top.

The generator that implements this design is [`crates/internal/margen-bindgen`](../crates/internal/margen-bindgen/README.md). What it currently generates, interface by interface, is in its [COVERAGE.md](../crates/internal/margen-bindgen/COVERAGE.md).

Contents:

1. [Pipeline](#1-pipeline)
2. [Objects: handles and reference counting](#2-objects-handles-and-reference-counting)
3. [Values: strings, numbers, booleans, nullable and optional values](#3-values)
4. [Enumerations](#4-enumerations)
5. [Dictionaries](#5-dictionaries)
6. [Sequences and frozen arrays](#6-sequences-and-frozen-arrays)
7. [Unions](#7-unions)
8. [Callbacks and callback interfaces](#8-callbacks-and-callback-interfaces)
9. [Errors](#9-errors)
10. [Attributes, operations, constants](#10-attributes-operations-constants)
11. [Overloads](#11-overloads)
12. [Inheritance and casting](#12-inheritance-and-casting)
13. [Static members and constructors](#13-static-members-and-constructors)
14. [Promise-returning members](#14-promise-returning-members)
15. [Extended attributes](#15-extended-attributes)
16. [Naming](#16-naming)
17. [Which crate exports what](#17-which-crate-exports-what)
18. [Threading](#18-threading)
19. [ABI stability and versioning](#19-abi-stability-and-versioning)
20. [Rust](#20-rust)
21. [Other languages](#21-other-languages)
22. [Worked examples](#22-worked-examples)
23. [What is skipped, and why](#23-what-is-skipped-and-why)

---

## 1. Pipeline

```
webkit/Source/WebCore/**/*.idl          WebKit's WebIDL, unchanged
        │  margen-bindgen (host tool, Rust, no WebKit C++)
        ▼
  margen/<group>.h      C header: the ABI (one per interface group)
  glue/<group>.cpp      C++ that implements the header by calling WebCore
  rust/<group>.rs       Rust safe wrappers over the header
  COVERAGE.md           what was generated, what was skipped and why
```

- **Input.** The `.idl` files under `webkit/Source/WebCore`, exactly as WebKit ships them. The generator parses WebKit's dialect of WebIDL itself: partial interfaces, `interface mixin` and `includes`, `#if` blocks, and WebKit's extended attributes (`[Conditional]`, `[EnabledBySetting]`, `[CallWith]`, `[ImplementedAs]`, `[Reflect]`, `[Custom*]` and the rest; see [section 15](#15-extended-attributes)). It reads every file, so that every type name is known, and generates only the interfaces in the bound API set ([section 17](#17-which-crate-exports-what)).
- **The ABI is decided by the IDL alone.** The C header for an interface depends only on its IDL, never on the C++ that implements it. A change in WebCore's C++ can break the glue (and the glue is checked against WebCore's headers) but cannot silently change the ABI.
- **The glue absorbs C++ differences.** The C++ implementation classes do not follow one shape: a getter may return `Element*`, `RefPtr<Element>` or `Ref<Element>`, an operation may return `T` or `ExceptionOr<T>`, a string may be `String` or `AtomString`. The glue calls them through a small set of C++ templates (shipped with the generator as `MargenGlue.h`) that accept all of these, the same way WebKit's JavaScript bindings do.
- **Output is deterministic.** The same input gives byte-identical output: files, declarations and members are always emitted in a fixed order (files sorted by path, members in IDL declaration order), and nothing depends on hash order, time or the machine.
- **The runtime is its own crate.** Strings, status codes, the last error, optional values, the document thread, the release queue and the ABI version are the same for every group. They are the [`margen-abi`](../crates/internal/margen-abi/README.md) crate: the C header `margen/abi.h`, its C++ side `margen/abi_glue.h`, and `abi.cpp`. It names no DOM type, so every exporting crate can use it. Every generated header includes it.
- **What the generated output adds to it is hand-written too.** A few pieces every group shares but `margen/abi.h` does not have live in `crates/internal/margen-bindgen/runtime/` and are copied into the output unchanged: `margen/common.h` (number and boolean lists, `MARGEN_INLINE`), `glue/MargenGlue.h` (the C++ templates the glue is written with, on top of `abi_glue.h`), `glue/runtime.cpp` (WebCore exceptions to status codes, which `margen-abi` cannot name, and the number list frees) and `rust/runtime.rs` (the Rust side the wrappers use).
- **Crates do not run the generator.** The generated files are committed. A crate compiles the glue for the interfaces it exports, like any other source file; the generator is never a build or runtime dependency.

## 2. Objects: handles and reference counting

Every WebIDL interface becomes an **opaque handle type**:

```c
typedef struct margen_node margen_node;
typedef struct margen_element margen_element;
```

A handle is a pointer to a live WebCore object. WebCore objects are reference counted (`Ref`, `RefPtr`), and a handle **owns one reference**:

- **Every handle a function gives you is a new reference.** You own it and must release it exactly once with `margen_<interface>_release` (or the release function of any interface it inherits from; they are the same operation).
- **Handles you pass in are borrowed.** The function does not take your reference; the object stays yours.
- `margen_<interface>_retain(h)` adds a reference and returns `h`, for when you need a second owner (a second language object, a copy stored elsewhere).
- `margen_<interface>_release_later(h)` releases from any thread ([section 18](#18-threading)).
- `NULL` is allowed in release, retain and release_later: they do nothing (retain returns `NULL`), like `free(NULL)`.
- Releasing your last reference never destroys an object that is still in use. A node in a document is kept alive by its parent; an observer that is observing is kept alive by the nodes it observes; a listener is kept alive by the target it is attached to. Your reference only stops *you* from keeping it alive.

So **there are no dangling handles**: as long as you hold a handle, the object it points to exists, even if it was removed from the document or the document itself was dropped by everyone else. What you can see through it then is what a script would see through a detached object (no parent, `isConnected` false, and so on).

Handles returned from a getter are new references even when the getter returns "the same object" every time (`[SameObject]` attributes such as `element.classList`): calling the getter twice gives two references to one object, each released once.

**Identity.** Two handles refer to the same object exactly when they are equal as pointers *after casting to the same interface* ([section 12](#12-inheritance-and-casting)). Languages use this to implement `==` and to keep a one-wrapper-per-object table if they want one.

**Cycles.** A cycle that runs through the host language (a listener closure that holds a handle to the node it listens on) cannot be seen by WebCore's reference counting. This is the host's responsibility, exactly as it is in any reference-counted FFI: hold the handle weakly in the closure, or remove the listener when done. The Rust wrappers document this on `add_event_listener`.

## 3. Values

### Strings

All strings cross the ABI as **UTF-8 with an explicit length**. Two struct types carry them:

```c
typedef struct margen_str    { const char* data; size_t len; } margen_str;     /* borrowed, input  */
typedef struct margen_string { char* data;       size_t len; } margen_string;  /* owned,    output */
void margen_string_free(margen_string s);
```

- **In:** `margen_str` points at the caller's bytes for the duration of the call; the bytes need not be NUL terminated and may contain NUL. Invalid UTF-8 is replaced with U+FFFD (like `TextDecoder`), so passing bytes never fails.
- **Out:** a `margen_string` is a fresh allocation the caller owns and frees with `margen_string_free`. It is always NUL terminated (`data[len] == 0`) as a convenience for C; `len` does not count the terminator.
- **Null:** a nullable string (`DOMString?`) is null when `data` is NULL. An empty string has a non-NULL `data` and `len == 0`. Output strings follow the same rule.
- **Length of the last string.** `size_t margen_last_string_length(void)` returns, for the calling thread, the `len` of the `margen_string` that the last generated function returned by value (0 for null). It exists for languages whose foreign-function interface cannot read a two-word struct returned by value (Bun's `bun:ffi` reads one register): they take the address from the return value and the length from here, before freeing. Strings written through a pointer, which is how most output strings travel, need nothing like it. The strings returned by `margen/abi.h` itself (`margen_last_error_name`, `margen_last_error_message`) do not set it; they have no NUL inside, so a caller reads them up to the terminator.
- WebCore stores strings as Latin-1 or UTF-16. DOM strings may contain unpaired surrogates, which UTF-8 cannot represent; on the way out they become U+FFFD. `DOMString`, `USVString`, `ByteString` and `CSSOMString` all use the same representation.

UTF-8 was chosen over UTF-16 because every target language either uses UTF-8 natively (Rust, Go, Swift, Python's C API, Node's N-API) or converts from it cheaply, and because nearly all DOM strings in practice (tag names, attribute names, class names, CSS) are ASCII.

### Numbers and booleans

| WebIDL | C | Rust |
|---|---|---|
| `boolean` | `bool` (`<stdbool.h>`) | `bool` |
| `byte` / `octet` | `int8_t` / `uint8_t` | `i8` / `u8` |
| `short` / `unsigned short` | `int16_t` / `uint16_t` | `i16` / `u16` |
| `long` / `unsigned long` | `int32_t` / `uint32_t` | `i32` / `u32` |
| `long long` / `unsigned long long` | `int64_t` / `uint64_t` | `i64` / `u64` |
| `float`, `unrestricted float` | `float` | `f32` |
| `double`, `unrestricted double` | `double` | `f64` |
| `DOMHighResTimeStamp`, `DOMTimeStamp` (typedefs) | `double`, `uint64_t` | `f64`, `u64` |

Typed languages pass numbers of the right width, so JavaScript's conversions (`ToInt32` wrapping, `[Clamp]`, `[EnforceRange]`) do not apply. Restricted `float`/`double` arguments (the ones *without* `unrestricted`) reject NaN and infinities with a `TypeError`, as in JavaScript.

### Nullable values

| Kind | Null is |
|---|---|
| handles | `NULL` |
| strings | `data == NULL` |
| sequences | `items == NULL` (and `len == 0`) |
| dictionaries passed by pointer | `NULL` |
| numbers, booleans, enumerations | an "optional" struct: `margen_optional_<type> { bool has_value; <type> value; }` |

The optional structs are defined once per value type in `margen/abi.h` (`margen_optional_bool`, `margen_optional_i32`, `margen_optional_f64`, ...) and per enumeration in that enumeration's header.

### Optional arguments

An optional argument can be left out by passing its null form from the table above; the glue then applies the IDL default, exactly as when a script leaves the argument out. Two refinements keep simple calls simple:

- An optional **number, boolean or enumeration with a default value** is a plain parameter; the default is written in the header next to it (`bool deep /* default: false */`). Pass the default to get default behaviour.
- An optional **dictionary** is a `const margen_<dict>*`; `NULL` means "all defaults".

## 4. Enumerations

A WebIDL `enum` (a set of strings) becomes a C enumeration whose names are the strings in upper snake case, prefixed with the enum's name:

```c
/* enum ScrollBehavior { "auto", "instant", "smooth" }; */
typedef enum margen_scroll_behavior {
    MARGEN_SCROLL_BEHAVIOR_AUTO = 0,
    MARGEN_SCROLL_BEHAVIOR_INSTANT = 1,
    MARGEN_SCROLL_BEHAVIOR_SMOOTH = 2,
} margen_scroll_behavior;
```

Values are numbered in declaration order from 0. The empty string becomes `EMPTY`; characters other than letters and digits become `_`; a value starting with a digit gets a leading `_`. Parameters of enumeration type are passed as `int32_t`-sized enums; a value outside the enumeration is rejected with `TypeError` (in JavaScript an unknown string throws the same error). The glue maps each value to WebCore's C++ enumerator by WebKit's own naming rule (`"smooth"` becomes `ScrollBehavior::Smooth`).

## 5. Dictionaries

A WebIDL `dictionary` becomes a C struct with one field per member, inherited members first, each list in declaration order:

```c
typedef struct margen_mutation_observer_init {
    size_t struct_size;                  /* sizeof(margen_mutation_observer_init) */
    bool child_list;                     /* default: false */
    bool has_attributes;                 /* attributes: no default */
    bool attributes;
    bool has_character_data;
    bool character_data;
    bool subtree;                        /* default: false */
    bool has_attribute_old_value;
    bool attribute_old_value;
    bool has_character_data_old_value;
    bool character_data_old_value;
    margen_str_slice attribute_filter;   /* absent when items == NULL */
} margen_mutation_observer_init;

void margen_mutation_observer_init_default(margen_mutation_observer_init* out);
```

- **`struct_size` comes first** and must be `sizeof` the struct as the caller compiled it. `margen_<dict>_default` sets it and fills every member with its IDL default. A newer library that has added members at the end reads only the members within `struct_size`, so old callers keep working ([section 19](#19-abi-stability-and-versioning)).
- **Members with a default** are plain fields, initialised by `_default`.
- **Members without a default** (and not `required`) can be absent. Handles, strings and sequences use their null form; numbers, booleans and enumerations get a `has_<member>` flag in front of the value.
- **`required` members** are plain fields that must be filled.
- **Dictionaries passed in** are borrowed: the strings, handles and slices inside point to caller memory for the duration of the call.
- **Dictionaries returned** (rare: Web Animations' `getTiming()` and `getComputedTiming()`) use a second struct, `margen_<dict>_result`, whose strings and handles are owned; `margen_<dict>_result_clear` releases them.

## 6. Sequences and frozen arrays

`sequence<T>` and `FrozenArray<T>` have the same representation. Variadic arguments (`DOMString... tokens`) are sequences too.

```c
/* in: borrowed */
typedef struct margen_str_slice  { const margen_str* items;   size_t len; } margen_str_slice;
typedef struct margen_node_slice { margen_node* const* items; size_t len; } margen_node_slice;
/* out: owned array of owned elements */
typedef struct margen_string_array { margen_string* items; size_t len; } margen_string_array;
typedef struct margen_node_array   { margen_node** items;  size_t len; } margen_node_array;
void margen_string_array_free(margen_string_array a);   /* frees every string, then the array */
void margen_node_array_free(margen_node_array a);       /* releases every handle, then the array */
```

The slice and array types are generated for each element type that is used. A returned sequence is a snapshot: it does not change when the document changes. **Live collections** (`NodeList`, `HTMLCollection`, `NamedNodeMap`, `DOMTokenList`) are interfaces, not sequences, so they stay live exactly as in a browser: `margen_node_list_length` and `margen_node_list_item` see the current state.

## 7. Unions

A union type becomes a tagged struct named after its member types (or after its `typedef` when it has one):

```c
/* (AddEventListenerOptions or boolean) */
typedef enum margen_add_event_listener_options_or_bool_tag {
    MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_ADD_EVENT_LISTENER_OPTIONS = 0,
    MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_BOOL = 1,
} margen_add_event_listener_options_or_bool_tag;

typedef struct margen_add_event_listener_options_or_bool {
    margen_add_event_listener_options_or_bool_tag tag;
    union {
        const margen_add_event_listener_options* add_event_listener_options;
        bool bool_value;
    } value;
} margen_add_event_listener_options_or_bool;
```

Unions are passed by value. Member types follow the same rules as standalone values (dictionaries by pointer, strings as `margen_str`). A nullable or optional union is passed by pointer, `NULL` meaning null or absent. A tag outside the union is a `TypeError`.

## 8. Callbacks and callback interfaces

WebIDL has two kinds of callback, and they map differently because they behave differently in the web platform.

### Callback functions

`callback MutationCallback = undefined (sequence<MutationRecord> mutations, MutationObserver observer);` is a plain function. It becomes a C function pointer plus user data, bundled in a struct passed by value:

```c
typedef void (*margen_mutation_callback_fn)(void* user_data,
                                            margen_mutation_record_slice mutations,
                                            margen_mutation_observer* observer);
typedef struct margen_mutation_callback {
    margen_mutation_callback_fn invoke;
    void* user_data;
    void (*free_user_data)(void* user_data);   /* may be NULL */
} margen_mutation_callback;
```

The engine wraps it in a reference-counted C++ object. When that object is destroyed (the observer is gone), the engine calls `free_user_data(user_data)` once, so a language can release the closure it stored there. The callbacks in the bound set are `MutationCallback`, `ResizeObserverCallback`, `IntersectionObserverCallback` and the animation frame callback; they all take this shape. WebKit's `[CallbackThisObject]` (the JavaScript `this` inside the callback) has no C equivalent and is dropped.

### Callback interfaces

`EventListener` and `NodeFilter` are *objects* with an operation. Their identity matters: `removeEventListener(type, listener)` removes the listener that is *the same object* as the one added. So a callback interface becomes a **handle**, created from a function pointer:

```c
typedef void (*margen_event_listener_handle_event_fn)(void* user_data, margen_event* event);
margen_event_listener* margen_event_listener_new(margen_event_listener_handle_event_fn handle_event,
                                                 void* user_data,
                                                 void (*free_user_data)(void* user_data));
void margen_event_listener_release(margen_event_listener* listener);
```

`NodeFilter`'s constants come with it (`MARGEN_NODE_FILTER_SHOW_ELEMENT`, `MARGEN_NODE_FILTER_FILTER_ACCEPT`).

You add and remove the same handle; adding it twice to the same target and type has no effect (as in JavaScript). `free_user_data` runs when the last reference goes, which is after it has been removed from every target and you have released your handle.

### Rules for every callback

- **Thread.** A callback runs on the document's thread ([section 18](#18-threading)), synchronously, from inside an engine call: `dispatchEvent`, an input event the host delivered, or the host's "run pending work" call that delivers mutation records, resize and intersection observations and animation frames.
- **Arguments are borrowed** for the duration of the call. Retain a handle to keep it.
- **The engine owns the user data from the call on.** `free_user_data` is called exactly once: when the engine drops the callback, or before the call that was given it returns if that call fails (for example on a `NULL` document).
- **Re-entrancy is allowed.** A callback may call any DOM function, including ones that dispatch further events or mutate the tree; this is exactly what scripts do.
- **Callbacks cannot throw.** A callback has no way to report an error to the engine, as in the web platform where an exception in a listener is reported and does not stop dispatch. Return values (only `NodeFilter.acceptNode` returns one) are returned directly.
- **Panics and exceptions must not cross the boundary.** Each language's binding catches them in its trampoline.

## 9. Errors

JavaScript reports failures by throwing a `DOMException` (or a `TypeError`/`RangeError`). In C every function that can fail returns a **status**:

```c
typedef int32_t margen_status;   /* MARGEN_OK (0) or an error code */
```

| Code | Name |
|---|---|
| 0 | `MARGEN_OK` |
| 1 to 25 | The `DOMException` legacy codes: `MARGEN_INDEX_SIZE_ERR` (1), `MARGEN_HIERARCHY_REQUEST_ERR` (3), `MARGEN_WRONG_DOCUMENT_ERR` (4), `MARGEN_INVALID_CHARACTER_ERR` (5), `MARGEN_NO_MODIFICATION_ALLOWED_ERR` (7), `MARGEN_NOT_FOUND_ERR` (8), `MARGEN_NOT_SUPPORTED_ERR` (9), `MARGEN_INUSE_ATTRIBUTE_ERR` (10), `MARGEN_INVALID_STATE_ERR` (11), `MARGEN_SYNTAX_ERR` (12), `MARGEN_INVALID_MODIFICATION_ERR` (13), `MARGEN_NAMESPACE_ERR` (14), `MARGEN_INVALID_ACCESS_ERR` (15), `MARGEN_TYPE_MISMATCH_ERR` (17), `MARGEN_SECURITY_ERR` (18), `MARGEN_NETWORK_ERR` (19), `MARGEN_ABORT_ERR` (20), `MARGEN_URL_MISMATCH_ERR` (21), `MARGEN_QUOTA_EXCEEDED_ERR` (22), `MARGEN_TIMEOUT_ERR` (23), `MARGEN_INVALID_NODE_TYPE_ERR` (24), `MARGEN_DATA_CLONE_ERR` (25) |
| 100 to 109 | `DOMException` names that have no legacy code: `EncodingError`, `NotReadableError`, `UnknownError`, `ConstraintError`, `DataError`, `TransactionInactiveError`, `ReadonlyError`, `VersionError`, `OperationError`, `NotAllowedError` |
| 200, 201 | `MARGEN_TYPE_ERROR`, `MARGEN_RANGE_ERROR` (WebIDL's simple exceptions) |
| 300 | `MARGEN_OUT_OF_MEMORY_ERROR` |

The legacy codes are the numbers `DOMException.code` has in every browser, so existing documentation applies directly.

**The message.** WebCore attaches a human-readable message to most exceptions ("The string did not match the expected pattern."). After a function returns an error, `margen_last_error_message()` returns it as an owned `margen_string`, and `margen_last_error_name()` returns the exception's name (`"SyntaxError"`), which follows from the status; `margen_last_error_code()` returns the status itself, and `margen_status_name()` / `margen_status_from_name()` convert between codes and names. Code outside the engine (a host adapter) that implements a Margen-style function records its failures with `margen_set_last_error()`. The last error is per thread, kept until the next failing call on that thread, and is never cleared by a successful call. This is the `errno` / `git_error_last` pattern; it keeps every signature to one status return.

**Which functions return a status.** The IDL does not say which members can throw: WebKit decides that in C++ (`ExceptionOr<T>`). So that the ABI depends on the IDL alone, the rule is by member kind:

- **Operations, setters and constructors** always return `margen_status`; their result, if any, goes to a final out parameter (`margen_node** result`). On failure the out parameter is left untouched.
- **Getters** return their value directly. They cannot throw, except those marked `[GetterMayThrowException]` in the IDL, which use the status form. If WebCore ever reports an exception from an unmarked getter, the getter returns the null or zero value and records the error as the last error.
- **Release, retain, casts and `_default`** never fail.

**Precondition violations.** A function that returns a status checks its handle and pointer arguments: `NULL` where a non-nullable handle, out parameter or callback is required gives `MARGEN_TYPE_ERROR` with a message naming the argument, and changes nothing. Functions that return their value directly (plain getters) do not check: passing `NULL` to them, or a dangling pointer to any function, is a programming error like passing `NULL` to `strlen`, and is undefined behaviour. The language bindings make both impossible.

## 10. Attributes, operations, constants

| IDL | C |
|---|---|
| `readonly attribute DOMString id;` | `margen_string margen_element_id(margen_element* self);` |
| `attribute DOMString id;` | the getter, plus `margen_status margen_element_set_id(margen_element* self, margen_str value);` |
| `Node appendChild(Node node);` | `margen_status margen_node_append_child(margen_node* self, margen_node* node, margen_node** result);` |
| `undefined normalize();` | `margen_status margen_node_normalize(margen_node* self);` |
| `const unsigned short ELEMENT_NODE = 1;` | `#define MARGEN_NODE_ELEMENT_NODE ((uint16_t)1)` |
| `static boolean supports(...)` | `margen_status margen_css_supports(..., bool* result);` (no `self`) |
| `constructor(MutationCallback callback);` | `margen_status margen_mutation_observer_new(margen_document* document, margen_mutation_callback callback, margen_mutation_observer** result);` (the document the callback belongs to; [section 13](#13-static-members-and-constructors)) |

- `self` is always the first parameter and is the handle of the interface that declares the member.
- An attribute's getter is named after the attribute; its setter adds `set_`. If that name collides with an operation of the same interface (an attribute `foo` and an operation `setFoo`), the getter becomes `get_<attribute>` and the setter `set_<attribute>_attribute`; the header notes the rename.
- `[PutForwards]` attributes (`element.classList = "a b"`, `element.style = "color: red"`) get no setter: the forwarding target has the setter (`margen_dom_token_list_set_value`, `margen_css_style_declaration_set_css_text`).
- `stringifier` becomes `margen_<interface>_to_string`. `iterable<T>` (for example `NodeList`) is covered by the interface's own `length` and `item`; no separate iterator is generated.
- Indexed and named getters (`getter Node? item(unsigned long index)`) are ordinary operations, named after their operation name.

## 11. Overloads

WebIDL overloads (several operations with one name) are distinguished in C by suffix. The **first** overload in declaration order keeps the plain name. Each further overload appends its parameter names: `scroll(optional ScrollToOptions options)` and `scroll(unrestricted double x, unrestricted double y)` become `margen_element_scroll` and `margen_element_scroll_x_y`. If that still collides, the parameter types are appended as well. Constructors follow the same rule with `margen_<interface>_new` as the plain name. Rust uses the same names as methods.

Overloads are rare in the bound set and are listed in COVERAGE.md so that the chosen names are easy to find.

## 12. Inheritance and casting

Interfaces inherit (`HTMLInputElement : HTMLElement : Element : Node : EventTarget`). In C++ the address of an object can differ between its base classes (multiple inheritance), so a C handle cannot simply be reinterpreted between C++ types. The rule that makes C casting free and safe:

> **Every handle of an inheritance tree points at the object's root-interface subobject.** For the node tree the root interface is `EventTarget`, so every `margen_node*`, `margen_element*` and `margen_html_input_element*` holds the object's `EventTarget*` address.

Consequences:

- **Upcasts are free**: all handles of one object have the same pointer value. The header has one inline function per ancestor, `margen_html_input_element_as_element(e)`, which is a pointer cast. Any of the object's handles can be passed to any of its ancestors' functions after that cast, and released by any ancestor's release function.
- **Downcasts are checked**: `margen_element* margen_element_downcast(margen_event_target* object)` returns the same object as an `Element`, or `NULL` if it is not one. It takes the root interface, so `margen_element_downcast(margen_node_as_event_target(node))` works from any interface in the tree. The glue checks every step from the root down with WebCore's own type checks (`is<Element>(...)`). A few classes have no such check and get a hand-written one: `ClipboardEvent`, `CustomEvent` and `FormDataEvent` compare the event's interface type; `HTMLModElement` (`del`, `ins`), `HTMLPreElement` (`pre`, `listing`, `xmp`) and `HTMLQuoteElement` (`q`, `blockquote`) compare the tag name; `HTMLUnknownElement` asks the element.
- **No downcast for `DOMRect`, `DOMPoint` and `DOMMatrix`.** WebCore keeps no runtime type for these geometry classes, so a `DOMRectReadOnly` cannot be told apart from a `DOMRect`; their headers have no `_downcast` function. A function that returns the mutable type returns it with that type.
- **Casts do not change reference counts.** The cast result is the same reference, not a new one; release it once, through any of its types.
- The glue turns a handle back into the C++ type with a `static_cast` from the root class, which is exact because the header's types guarantee what the object is.

Interfaces without an IDL parent are their own root (`CSSRule`, `DOMRectReadOnly`, `MutationRecord`, ...).

## 13. Static members and constructors

- **Constructors** (`constructor(...)` in the IDL) become `margen_<interface>_new`, with overload suffixes when needed ([section 11](#11-overloads)). The new object is returned through `result` as a new reference.
- **Context arguments.** Some members need the document they run in (`[CallWith=Document]`, `[CallWith=CurrentScriptExecutionContext]` and similar; in JavaScript this is the current global). For members of a node, the glue uses the node's own document. Otherwise, and for constructors and static members, the C function takes an explicit leading `margen_document* document` parameter: `margen_event_target_new(document, &target)`, `margen_custom_event_new(document, type, init, &event)` where the constructor needs one.
- **Static operations and attributes** (`CSS.supports(...)`, `CSS.escape(...)`) have no `self`.
- **Factory methods** such as `document.createElement` are ordinary operations on the document.

## 14. Promise-returning members

There is no JavaScript engine and therefore no `Promise`. WebCore's promise members went with JavaScript (see [STUBS.md](STUBS.md): WebAnimation `ready`/`finished`, `CSSStyleSheet.replace`, image `decode`, font loading). The design for bringing them back:

```c
typedef struct margen_css_style_sheet_replace_done {
    void (*settle)(void* user_data, margen_status status, margen_css_style_sheet* value);
    void* user_data;
    void (*free_user_data)(void* user_data);
} margen_css_style_sheet_replace_done;
margen_status margen_css_style_sheet_replace(margen_css_style_sheet* self, margen_str text,
                                             margen_css_style_sheet_replace_done done);
```

A promise-returning member takes a **completion** struct. The returned status reports only immediate failures (the synchronous part of the algorithm). Later, on the document thread, the engine calls `settle` exactly once: with `MARGEN_OK` and the value when the promise would resolve, or with the error status when it would reject (the message is the last error during the call). Then `free_user_data` runs. Languages map this onto their own futures (`async` in Rust, C#, Swift, Python; a channel in Go; a `Promise` in Node).

Until WebCore regains promise-shaped C++ for these members, the generator skips them and says so in COVERAGE.md.

## 15. Extended attributes

WebKit's IDL carries about 130 extended attributes. Most exist for the JavaScript engine. What the generator does with each kind:

**Used (they change what is generated):**

| Attribute | Effect |
|---|---|
| `ImplementedAs=name` | The C++ member or class name differs from the IDL name. The C name keeps the IDL name. |
| `ImplementedBy=Class` | The member is a static function `Class::member(impl, ...)` in a supplemental class (on partial interfaces). |
| `Reflect`, `ReflectURL`, `ReflectSetter` | The attribute reflects a content attribute; the glue calls `getAttribute`-style helpers with the attribute name (`HTMLNames::hrefAttr`), exactly as WebKit's own generator does. |
| `Conditional=X` | The member or interface exists only if the engine is built with `ENABLE(X)`. Features that Margen's build turns off are skipped, with the feature named in COVERAGE.md; features it turns on are generated with a compile-time check in the glue. |
| `EnabledBySetting=X` | The member exists only if a runtime setting is on. The member is always in the ABI; the glue checks the setting through the object's document and returns `MARGEN_NOT_SUPPORTED_ERR` when it is off (getters return null). Interfaces that are not nodes have no document to ask; their setting-gated members are skipped and listed. |
| `CallWith=...`, `SetterCallWith=...` | Context argument; see [section 13](#13-static-members-and-constructors). Contexts that exist only with JavaScript (`CurrentGlobalObject`, `ActiveWindow`, `FirstWindow`, `EntryDocument`, ...) cause the member to be skipped. |
| `CEReactions` | Custom element reactions are processed around the call (the glue opens a `CustomElementReactionStack` scope where WebCore still has one). |
| `NewObject`, `SameObject` | Documentation only: every returned handle is a new reference anyway ([section 2](#2-objects-handles-and-reference-counting)). |
| `ReturnValue` | The operation returns this argument (`appendChild` returns the node). The glue calls the C++ method and returns the argument. |
| `ResultField=name` | The C++ method returns a struct; the IDL value is its `name` field. |
| `AtomString` | The argument is converted to WebKit's `AtomString` rather than `String`. Not visible in C. |
| `LegacyNullToEmptyString` | A null string argument means the empty string. Applied by the glue; in C the parameter is still non-nullable. |
| `GetterMayThrowException`, `SetterMayThrowException` | Selects the status form for getters ([section 9](#9-errors)). |
| `Custom`, `CustomGetter`, `CustomSetter` | WebKit implements these by hand in JavaScript-specific C++. The generator uses a hand-written C++ body from its overrides table when one exists (for example `addEventListener`); otherwise the member is skipped and listed. |
| `PutForwards` | No setter is generated ([section 10](#10-attributes-operations-constants)). |
| `LegacyWindowAlias`, `LegacyFactoryFunction` | Ignored; one name per interface. |

**Ignored (meaningful only to a JavaScript engine or to cross-origin security, which the trusted single-origin profile does not have):** `Exposed`, `Global`, `SecureContext`, `CheckSecurity*`, `DoNotCheckSecurity*`, `LegacyUnforgeable`, `LegacyOverrideBuiltIns`, `LegacyLenientThis`, `LegacyLenientSetter`, `Replaceable`, `NotEnumerable`, `Unscopable`, `LegacyNoInterfaceObject`, `JSCustom*`, `CustomIsReachable`, `GenerateIsReachable`, `CustomToJSObject`, `JSGenerateToNativeObject`, `JSCustomMarkFunction`, `DOMJIT`, `ExportMacro`, `ConstantsEnum`, `DoNotCheckConstants`, `CachedAttribute`, `IsImmutablePrototypeExoticObjectOnPrototype`, `SkipVTableValidation`, `EnabledForWorld`, `Clamp`, `EnforceRange`, `AllowShared`, `ReportExtraMemoryCost`, `ActiveDOMObject`, `DelegateToSharedSyntheticAttribute`, and similar.

## 16. Naming

**C.** Everything starts with `margen_` (types and functions) or `MARGEN_` (macros and enumeration values).

- Interface `HTMLInputElement` becomes `margen_html_input_element`. Names are split into words at case changes, keeping acronyms together (`HTMLInputElement` is `html` `input` `element`, `getBoundingClientRect` is `get` `bounding` `client` `rect`, `innerHTML` is `inner` `html`, `baseURI` is `base` `uri`), then joined with `_` in lower case.
- Members: `margen_<interface>_<member>`: `margen_element_get_bounding_client_rect`, `margen_dom_token_list_add`, `margen_node_first_child`.
- Constants: `MARGEN_<INTERFACE>_<CONSTANT>`: `MARGEN_NODE_ELEMENT_NODE`, including the constants of callback interfaces (`MARGEN_NODE_FILTER_SHOW_ELEMENT`).
- The name is the one the web sees: WebKit's `[InterfaceName=...]` wins over the IDL name, so WebKit's `WebAnimation` is `margen_animation` (`Animation` in Rust), `DOMSelection` is `margen_selection` and the `DOMCSSNamespace` namespace is `margen_css`.
- Dictionaries, enumerations, callbacks: `margen_<name>`; enumeration values `MARGEN_<ENUM>_<VALUE>`.

**Rust.** Types keep the IDL name in Rust's camel case with acronyms as words (`HtmlInputElement`, `DomTokenList`, `CssStyleDeclaration`); methods use the same snake case as C without the prefix (`element.get_bounding_client_rect()`, `class_list.add(&["a"])`, `node.first_child()`); setters are `set_<attribute>`. Rust keywords get a trailing underscore (`type_()`, `r#loop` is never used). Rust types are idiomatic: `&str` in, `String` out, `Option<T>` for nullable values, `Vec<T>` for sequences, slices for sequence arguments, `Result<T, DomException>` for every status-returning function, Rust enums for WebIDL enumerations and unions, structs with `Default` for dictionaries, and closures for callbacks.

## 17. Which crate exports what

**Interface groups.** The bound API set is divided into groups. Each group has one C header (`margen/<group>.h`), one glue file and one Rust module, and is exported by one crate. A program that links a crate gets exactly the groups that crate exports. Groups, in layer order (a group may refer to types of groups above it in this table, never below):

| Group | Header | Exported by | Contents |
|---|---|---|---|
| (runtime) | `margen/abi.h` | `margen-abi` | Strings, status codes, last error, optional values, the document thread, the release queue, the ABI version |
| (shared) | `margen/common.h` | `domtree` | Number and boolean lists, with `glue/runtime.cpp` (exceptions to status codes) |
| `dom` | `margen/dom.h` | `domtree` | DOM core: `EventTarget`, `Event`, `CustomEvent`, `Node`, `Document`, `DocumentFragment`, `ShadowRoot`, `Element`, `Attr`, `CharacterData`, `Text`, `Comment`, `CDATASection`, `ProcessingInstruction`, `DocumentType`, `NodeList`, `HTMLCollection`, `NamedNodeMap`, `DOMTokenList`, `DOMImplementation`, `NodeIterator`, `TreeWalker`, `NodeFilter`, `AbortController`, `AbortSignal`, `MutationObserver`, `MutationRecord`, `AbstractRange`, `Range`, `StaticRange`, ARIA reflection, and the mixins they include |
| `html` | `margen/html.h` | `markdom` | HTML element interfaces including forms and inputs, `ValidityState`, `HTMLFormControlsCollection`, `HTMLOptionsCollection`, `RadioNodeList`, `DOMStringMap`, the HTML parts of `Document` |
| `cssom` | `margen/cssom.h` | `cssstyle` | `CSSStyleDeclaration`, `CSSStyleProperties`, `CSSStyleSheet`, `StyleSheet`, `StyleSheetList`, `MediaList`, `CSSRuleList` and the `CSSRule` family, `CSS` namespace, `element.style`, `document.styleSheets`, `getComputedStyle`-style members on nodes |
| `web_animations` | `margen/web_animations.h` | `animtimeline` | `Animation`, `KeyframeEffect`, `AnimationEffect`, timelines, `CSSAnimation`, `CSSTransition`, animation events, `element.animate`, `getAnimations` |
| `cssom_view` | `margen/cssom_view.h` | `boxlayout` | `DOMRect`, `DOMRectReadOnly`, `DOMRectList`, `DOMPoint`, `DOMQuad`, `DOMMatrix`, element geometry (`getBoundingClientRect`, `getClientRects`, `offset*`, `client*`, `scroll*`), scrolling operations, `elementFromPoint` |
| `ui_events` | `margen/ui_events.h` | `pagerun` | `UIEvent`, `MouseEvent`, `KeyboardEvent`, `FocusEvent`, `WheelEvent`, `InputEvent`, `CompositionEvent` and their init dictionaries |
| `pointer_events` | `margen/pointer_events.h` | `pagerun` | `PointerEvent`, pointer capture members of `Element` |
| `drag_drop` | `margen/drag_drop.h` | `pagerun` | `DragEvent`, `DataTransfer`, `DataTransferItem`, `DataTransferItemList` |
| `selection` | `margen/selection.h` | `pagerun` | `Selection`, `document.getSelection` |
| `resize_observer` | `margen/resize_observer.h` | `pagerun` | `ResizeObserver`, `ResizeObserverEntry`, `ResizeObserverSize` |
| `intersection_observer` | `margen/intersection_observer.h` | `pagerun` | `IntersectionObserver`, `IntersectionObserverEntry` |

**Members follow their file, then move up.** A member belongs to the group of the IDL file that declares it, so a partial interface (`Element+CSSOMView.idl`) or a mixin adds members to the crate that implements them, not to the crate that owns the interface. If a member's signature names a type from a higher group, the member moves up to that group: `document.body` returns an `HTMLElement`, so `margen_document_body` is exported by `markdom`, not `domtree`. The C++ glue is compiled by the exporting crate, which links the crate that owns the C++ it calls; dependencies point down only, as in [the architecture](ARCHITECTURE.md#rules-that-keep-crates-independent).

**Handle types are declared where they are first needed.** An opaque handle type and its release function belong to the group of its interface. A lower group that only passes a higher group's handle through never needs to, because of the move-up rule.

**Types outside the bound set.** WebKit's IDL also describes `Window`, `Navigator`, SVG, `FontFaceSet` and other APIs that are not in the bound set. Members that mention them are skipped and listed in COVERAGE.md with the type that caused it.

## 18. Threading

The DOM is single-threaded. Each document belongs to the thread that created it (WebKit's main thread, which the host designates when it initialises the engine), and:

- **Every function must be called on the document's thread**, including `release`. Debug builds assert this.
- **Callbacks run on that thread**, from inside engine calls ([section 8](#8-callbacks-and-callback-interfaces)).
- **Which thread.** The host makes a thread the document thread with `margen_init_document_thread()` (it runs WTF's main-thread initialisation; the first caller wins); `margen_is_document_thread()` tells whether the calling thread is it.
- **Releasing from another thread.** Languages whose garbage collector finalises objects on another thread (C#, Java, Go, Python with threads) call `margen_<interface>_release_later(handle)` (or the untyped `margen_release_later(handle, release_function)`), which is thread-safe and queues the release. The queue is drained on the document thread by `margen_drain_release_queue()` (it returns how many releases ran), which the host calls from its loop (the page runtime calls it as part of running pending work).
- A server that wants to use the DOM from many threads runs one engine thread and sends work to it (an actor or a message queue); the engine does not lock.

## 19. ABI stability and versioning

- **Version.** `margen_abi_version()` returns `MARGEN_ABI_VERSION`, an integer that changes whenever a published signature or struct layout changes incompatibly. A binding checks it once at load time against the version it was generated for.
- **What can change without a new version:** new functions, new handle types, new enumeration values (callers must treat unknown values as unknown), new members appended to a dictionary (`struct_size` lets an older caller pass a shorter struct), new groups.
- **What needs a new version:** removing or renaming a function, changing a parameter or return type, reordering an enumeration or a struct. Because the ABI is generated from WebIDL, these happen only when the WebIDL itself changes incompatibly (rare, and usually a web-compatibility break that browsers avoid), or when the generator's rules change.
- **Symbols are plain C**: no C++ types, no exceptions, no `long` (whose size differs between platforms), only fixed-width integers, `size_t`, `bool`, `float`, `double`, pointers and the structs above. All exported functions use the platform's default C calling convention and are marked `MARGEN_API` (visibility on ELF and Mach-O; on Windows `__declspec(dllexport/dllimport)` when the library is built as a DLL, `MARGEN_SHARED`).
- **Generated per release.** Bindings for other languages are generated from the same headers at the same version, so they never drift from the library.

## 20. Rust

Rust is the first language on top of the ABI and is generated by the same tool, one module per group:

- A handle type is a struct holding a non-null pointer. `Drop` releases, `Clone` retains, `PartialEq` compares identity.
- Inheritance uses `Deref`: `HtmlInputElement` derefs to `HtmlElement`, which derefs to `Element`, then `Node`, then `EventTarget`, so every inherited method is available with `.`, as in JavaScript. An upcast is a reference through `Deref` (`let node: &Node = &element;`), or an owned handle with `Node::clone(&element)`. A downcast takes the root interface: `Element::downcast(&target)` returns `Option<Element>` (`Element::downcast(&node)` works through `Deref`).
- Equality is identity, like `===` in JavaScript: two handles are equal when they are the same engine object.
- **Members a higher group adds are in an extension trait.** Rust does not allow a crate to add inherent methods to another crate's type, and the groups are exported by different crates ([section 17](#17-which-crate-exports-what)). So the members that, for example, the `cssom_view` group adds to `Element` are methods of the trait `ElementCssomView`, implemented for `Element` in that group's module; `use margen::cssom_view::*` brings them into scope, and then `element.get_bounding_client_rect()` reads as usual. The trait is named `<Interface><Group>` (`DocumentHtml`, `ElementCssomView`, `DocumentSelection`).
- A namespace (`CSS`) is a unit struct with associated functions: `Css::supports(&document, "display", "grid")`.
- Failing calls return `Result<T, DomException>`; `DomException` carries the code, name and message.
- Strings are `&str` in and `String` out; nullable values are `Option`; sequences are slices in and `Vec` out; dictionaries are plain structs with `Default`; enumerations and unions are Rust enums.
- Callbacks are closures: `MutationObserver::new(&document, |records, observer| { ... })`, `EventListener::new(|event| { ... })`. The closure is called through an `extern "C"` function, so a panic inside it aborts the process with a message instead of unwinding into C++ (which would be undefined behaviour).
- **Handles are `Send` and `Sync`** (decided 2026-12-21, replacing `!Send`): a call made on the document's thread runs directly; a call from any other thread is handed to the document's thread and waits for the result, so any thread can use any handle. `page.batch(|doc| { ... })` runs many calls on the document's thread in one hop.
- **Their runtime module is still their own.** The wrappers use a small `runtime` module of their own (status checks, string conversion, `DomException`) over the C functions of `margen/abi.h`. `margen-abi` has its own Rust layer (`Handle<I>`, `Str`, `OwnedString`, `check`, callback helpers) for the same job. The generated modules move onto it when the first crate exports generated bindings and links `margen-abi`; until then the generator's tests check the wrappers without building any C++, which depending on `margen-abi` would need.

### Composition: you assemble the pipeline (decided 2026-12-21, replaces "importing adds members")

Nothing is added implicitly: importing or installing a crate changes nothing. The user builds the page from the stages they choose, in every language:

```rust
let page = Page::builder()
    .style(margen_cssstyle::StyleEngine::new())
    .layout(margen_boxlayout::LayoutEngine::new())
    .build(PageConfig { viewport: (800, 600), ..Default::default() });
```

```python
page = Page(viewport=(800, 600), style=StyleEngine(), layout=LayoutEngine())
```

- **You choose how far up the pipeline to go; you do not replace the middle.** Each stage is built from the one below it (`LayoutEngine::new(&style)`), so the order is fixed, a missing lower stage is a compile error in Rust and a `TypeError` elsewhere, and the boundaries are the crate boundaries the build already enforces. Style, layout and paint are not user-replaceable: their interfaces (computed style, the box tree, invalidation) are large and change with the engine, and freezing them would lock the engine in.
- **The page keeps the stages up to date** with WebKit's own update machinery (a DOM change reruns style, then layout, then paint as needed); the user never coordinates stages.
- **Replaceable only at the edges, where the interfaces are small:** in, through `PageConfig` (fetch, fonts, clock) and the input calls; out, by taking the box tree or display list and drawing it with your own renderer instead of `pixpaint`.
- The web API is always present on the objects (the WebIDL defines it); a member whose stage is not in the page fails with `NotSupportedError` naming the stage it needs.
- Each stage also works without a page, as plain functions on data: `margen_cssstyle::compute(&doc, &env)` gives computed styles, `margen_boxlayout::layout(&doc, &styles, viewport)` gives the box tree, `margen_pixpaint::paint(&boxes, ...)` gives pixels. Run the steps yourself and stop at any one.
- Packages per crate keep their names in every language (`margen-boxlayout` on crates.io and PyPI, `@margen/boxlayout` on npm). Where the sections below say a `prelude`, an import or an installed package adds members, this section replaces that.

### The public Rust API (decided 2026-12-21)

```rust
use domtree::{Page, PageConfig};   // the page and the DOM
use cssstyle::prelude::*;          // adds computed styles and media queries
use boxlayout::prelude::*;         // adds geometry: get_bounding_client_rect, offset_width, ...

let page = Page::new(PageConfig { viewport: (800, 600), ..Default::default() });
page.load_html("<h1 class=title>Hello</h1>", "https://example.test/")?;

let document = page.document();
let h1 = document.query_selector("h1.title")?.expect("a heading");
h1.set_text_content(Some("Hi"));
h1.style().set_property("color", "red", "")?;
let rect = h1.get_bounding_client_rect();
h1.add_event_listener("click", |event: &Event| println!("{}", event.type_()))?;
```

- **Everything the web has an API for is the web's API**, with the web's behaviour. Names are the WebIDL names in snake_case (`query_selector`, `add_event_listener`, `text_content`); getters have no `get_` prefix unless the web name has one (`get_bounding_client_rect`), setters are `set_<name>`.
- **`Page` is the only non-standard type.** It is what a browser provides around a document, in four groups: creating and configuring it (`Page::new` with viewport, device scale, colour scheme, fonts and the fetch callback), loading content (`navigate(url)`, `load_html(html, base_url)`), time (`advance(ms)` runs animations, timers and rendering steps) and input and output (`pointer`, `key`; `render`, `display_list`, `boxes`). It also gives the web's `window` members (`get_computed_style`, `match_media`, `inner_width`). `Page` lives in `domtree`; each crate's `prelude` adds the methods that crate provides, so a method from a crate you did not add is a compile error.
- **A document on its own** (no page, no style, no layout) uses the web's own call: `Document::parse_html_unsafe(html)`.
- **Errors:** a member that can throw returns `Result<T, DomException>`; nullable values are `Option`.
- **Events and callbacks are closures.** An `async` way to wait for events may come later; it is not in the first version.
- **No `dom!` macro.** Writing `el.textContent = x` as `el.set_text_content(x)` is the normal Rust mapping, and a macro would weaken completion and error messages. It can be added later without changing anything else.
- **The crates' current small Rust APIs** (`cssstyle::computed_value` and the like) become test-only once the generated API runs on the engine, so there is one way to do each thing.

### The public Python API (decided 2026-12-21)

```python
from margen import Page

page = Page(viewport=(800, 600), scale=2.0, color_scheme="dark")
page.load_html("<h1 class=title>Hello</h1>", base_url="https://example.test/")

document = page.document
h1 = document.query_selector("h1.title")
h1.text_content = "Hi"                      # attributes are properties
h1.style.background_color = "red"
rect = h1.get_bounding_client_rect()
print(rect.width, page.get_computed_style(h1).color)

for p in document.query_selector_all("p"):  # lists iterate, index and have len()
    p.class_list.add("seen")

h1.add_event_listener("click", lambda event: print(event.type))
png = page.render().to_png()
```

- **One Python package per crate, as in Rust:** `margen-htmlparse`, `margen-markdom`, `margen-domtree`, `margen-cssstyle`, `margen-boxlayout`, `margen-pixpaint` and the rest on PyPI, imported as `margen.htmlparse`, `margen.cssstyle`, ... (one `margen` namespace). Each declares the crates below it as dependencies, so `pip install margen-boxlayout` brings the DOM and style with it and nothing above layout. `margen` alone is a meta-package that installs all of them. Each wheel ships only its own crate's native library, which links the one in the wheel below it, so the DOM exists once and every package sees the same objects.
- **Installing a crate adds its members, as in a browser:** `import margen.boxlayout` makes `el.get_bounding_client_rect()` work, as `use boxlayout::prelude::*` does in Rust. Calling a member whose crate is not installed raises `AttributeError` naming the package to install (`pip install margen-boxlayout`). The stubs list every member, each saying which package provides it.
- **Names follow Python (PEP 8): the WebIDL names in snake_case.** Attributes are properties, so `el.text_content = "Hi"`, `el.id`, `el.style.background_color = "red"` read as in JavaScript. Methods are methods: `query_selector`, `add_event_listener`.
- **`Page` is the only non-standard type**, with the same four groups as in Rust: `Page(viewport=..., scale=..., color_scheme=..., fonts=..., fetch=...)`; `load_html(html, base_url=...)` and `navigate(url)`; `advance(ms)`; `pointer`, `key`, `render`, `display_list`, `boxes`. It also has the web's `window` members (`get_computed_style`, `match_media`, `inner_width`). A document on its own is `Document.parse_html_unsafe(html)`.
- **Values:** `null` is `None`; strings are `str`; sequences are lists; dictionaries are keyword arguments or `dict`; enumerations are strings, as in JavaScript (`color_scheme="dark"`). Live lists (`NodeList`, `HTMLCollection`) support `len()`, indexing and iteration.
- **Errors raise `DOMException`**, with `.name` and `.code`, and a subclass per DOM error name (`NotFoundError`, `HierarchyRequestError`, ...). The DOM's `SyntaxError` is `DOMSyntaxError` so it does not shadow Python's.
- **Callbacks are plain callables.** An exception raised inside one is reported through `sys.unraisablehook` and does not reach the engine.
- **Threads:** any thread can use any object. Calls on the page's thread (the thread that created it) go straight in; calls from other threads are handed to it, as in Rust. The GIL is released only for heavy calls (loading, layout, rendering, navigation), never for getters, because releasing it costs about 50 ns. Free-threaded Python (3.13t and later) is supported. An `asyncio` API may come later.
- **Rendering output** supports the buffer protocol, so `numpy.asarray(page.render())` and Pillow read the pixels without a copy.
- **Typed:** the package ships `.pyi` stubs generated from WebIDL and `py.typed`, so editors complete every member.
- **Speed: about 30 to 40 ns a call** (a plain Python attribute read is about 15 ns). The extension is generated from WebIDL as a CPython extension (PyO3) using the fast calling convention: arguments arrive as an array, attributes are type slots. A node keeps its Python wrapper, so the same node is always the same object (and `is` works) with no allocation. Strings cross without a UTF-8 round trip (WebKit and CPython both keep Latin-1 or UTF-16 forms) and common names (tags, CSS properties) are interned. Bulk results (`boxes()`, node lists, pixels) cross once as a buffer. One wheel per CPython version and platform; Python 3.10 or newer.

### The public JavaScript API: Bun first, Node too (decided 2026-12-21)

```ts
import { Page } from "margen";

const page = new Page({ viewport: [800, 600], scale: 2, colorScheme: "dark" });
page.loadHTML("<h1 class=title>Hello</h1>", { baseURL: "https://example.test/" });

const { document } = page;
const h1 = document.querySelector("h1.title")!;
h1.textContent = "Hi";
h1.style.backgroundColor = "red";
console.log(h1.getBoundingClientRect().width, page.getComputedStyle(h1).color);

for (const p of document.querySelectorAll("p")) p.classList.add("seen");
h1.addEventListener("click", (event) => console.log(event.type));

await Bun.write("page.png", page.render().toPNG());
```

- **It is the DOM you already know.** Names, casing, properties and behaviour are exactly the browser's (`textContent`, `querySelectorAll`, `classList`), because JavaScript is the language the web APIs were written for. Code written for a browser's DOM runs unchanged against `page.document`.
- **One npm package per crate, as in Rust and Python:** `@margen/htmlparse`, `@margen/domtree`, `@margen/cssstyle`, `@margen/boxlayout`, `@margen/pixpaint` and the rest, each depending on the crates below it and shipping only its own native library; `margen` is the meta-package with all of them. Importing a package adds its members (`import "@margen/boxlayout"` makes `getBoundingClientRect()` work); a member whose package is missing throws a `TypeError` naming the package to install. Prebuilt binaries per platform are optional dependencies of each package. The backend is chosen at load: **`bun:ffi` under Bun** (calls straight into the C ABI, no addon to build), and **a Node-API addon under Node** 20 or newer. Both backends pass the same conformance suite; the API is identical.
- **`Page` is the only non-standard type**, with the same four groups as in Rust and Python: `new Page({ viewport, scale, colorScheme, fonts, fetch })`; `loadHTML(html, { baseURL })` and `navigate(url)`; `advance(ms)`; `pointer`, `key`, `render`, `displayList`, `boxes`. It has the web's `window` members (`getComputedStyle`, `matchMedia`, `innerWidth`). A document on its own is `Document.parseHTMLUnsafe(html)`.
- **Values are JavaScript's:** `null` for null, arrays for sequences, plain objects for dictionaries, strings for enumerations. Errors are thrown `DOMException` objects with `.name` and `.code`, as in a browser.
- **Callbacks are functions.** An exception thrown inside one is reported (`reportError`) and does not reach the engine.
- **The rule for every language:** the packages mirror the crates. You install the crates you need and get exactly their size and their members; `margen` (or `margen` on npm, or the `margen` CMake target) is only a convenience that pulls in all of them.
- **The engine runs on its own thread** and the page's thread is that thread; JavaScript calls hand off to it, and events and callbacks are delivered back on the JavaScript thread through the event loop, so nothing ever blocks or races the main thread. Long work (`navigate`, `render`) also has promise versions (`await page.navigateAsync(url)`, `await page.renderAsync()`).
- **Typed:** the package ships TypeScript declarations generated from the same WebIDL (the shapes match `lib.dom.d.ts`), so editors complete everything.
- **Bun's single-file executables** (`bun build --compile`) work: the native library is embedded and extracted at start.

## 21. Other languages

Every other language binds the C ABI. The headers are designed so that each language's standard FFI can consume them, preferably by generating the binding from the headers:

| Language | Mechanism | Notes |
|---|---|---|
| Python | `cffi` (API mode) reading the headers, or `ctypes` | A class per interface with `__del__` (or `weakref.finalize`) calling `margen_release_later`; properties for attributes; `DomException` subclasses per code; callbacks through `ffi.callback`, user data is a handle into a table that keeps the Python callable alive until `free_user_data`. |
| Go | `cgo` | All engine calls on one goroutine locked to its OS thread (`runtime.LockOSThread`); `runtime.SetFinalizer` queues `margen_release_later`; callbacks through exported Go functions and `cgo.Handle` as user data. |
| C# | P/Invoke (`LibraryImport` source generator) | `SafeHandle` subclasses per root interface, `ReleaseHandle` calls `margen_release_later` (finalizers run on another thread); callbacks through `UnmanagedCallersOnly` functions and `GCHandle` user data. |
| Swift | The headers as a Clang module (`module.modulemap`) | Final classes wrapping the handle, `deinit` releases; `throws` for status-returning functions; closures boxed with `Unmanaged` as user data. Swift's C++ interop is not needed. |
| JavaScript on Bun | `bun:ffi` (`dlopen`) | Nothing to compile, and it works in a `bun build --compile` executable. `bun:ffi` has no structs by value, so a `margen_str` argument is passed as its two words, which is how the platform conventions pass such a struct (registers on x86-64 System V and AArch64, a pointer to a copy on Windows), and a `margen_string` result is read as its address plus `margen_last_string_length()`. Bun finalises objects on the thread that owns them, so a collected wrapper releases directly. Callbacks are `JSCallback`s through one shared function and an id as user data. Dictionaries and unions are byte buffers laid out as the headers say. |
| JavaScript on Node | N-API addon (or `koffi`) | Wrappers created with `napi_wrap`, release in the finalizer (N-API finalizers run on the main JS thread, which must be the document thread); callbacks through `napi_threadsafe_function` only if the engine runs on another thread. |

Common rules for all of them: keep one engine thread; free every owned string and array with its free function; never let an exception or panic unwind through a callback; treat unknown enumeration values as unknown; check `margen_abi_version()` at load.

One JavaScript package, `margen`, serves both runtimes. The classes are generated once (`templates/node`, which both use) and run on either backend: the Bun backend is a generated table of the C functions (`templates/bun`) read by a small hand-written runtime, and the Node backend is the addon. The backend is chosen when the library loads: Bun uses `bun:ffi`, Node the addon, and `MARGEN_BACKEND` overrides it.

### Cost of a call

A call from a binding into the library costs the foreign call itself plus the work the binding does around it. Every binding is built so that most of that work happens once, and so that a program can keep the number of crossings small:

- **One crossing per call.** A web API call is one C function call, with no second call to read a result: values come back as the return value or through a pointer argument, and an owned string comes back with its length. (The two exceptions are errors, which read the last error only after a call failed, and Bun, which reads the length of a returned string with a second, trivial call because `bun:ffi` cannot read a struct.)
- **No thread hop.** The binding runs on the document thread and calls the library from it: there is no queue, message or lock between the caller and the engine. The only cross-thread work is releasing a wrapper that a garbage collector finalises elsewhere, which is queued and runs when the document thread drains it.
- **Strings are converted once.** A string is encoded to UTF-8 on the way in and decoded on the way out, once each, with its length, never scanned for a terminator. A result that is only handed back (a node's `id` passed to `setAttribute`) is still converted twice; keep a value in the language if it is used often.
- **Batch coarse-grained calls.** What a binding cannot remove is the crossing, so prefer one call that does a lot (`element.innerHTML = markup`, `setAttribute` once with the whole value, `classList.add("a", "b")`) to many calls that each do a little, and read a value once instead of in a loop.

`bindings/bench.py` measures four things in every language against the test double (a no-op call, a string round trip, retaining and releasing a handle, and a callback), so the cost of the binding is seen apart from the engine's own work. The results and the machine they were taken on are in [bindings/README.md](../bindings/README.md#cost-of-a-call).

## 22. Worked examples

### `element.getBoundingClientRect()`

```webidl
// Element+CSSOMView.idl
DOMRect getBoundingClientRect();
// DOMRectReadOnly.idl
readonly attribute unrestricted double x; /* ... y, width, height, top, right, bottom, left */
```

The operation is declared in `Element+CSSOMView.idl`, so it is in the `cssom_view` group, exported by `boxlayout`.

```c
#include <margen/cssom_view.h>

margen_dom_rect* rect = NULL;
if (margen_element_get_bounding_client_rect(element, &rect) == MARGEN_OK) {
    margen_dom_rect_read_only* r = margen_dom_rect_as_dom_rect_read_only(rect);
    printf("%g x %g at (%g, %g)\n",
           margen_dom_rect_read_only_width(r), margen_dom_rect_read_only_height(r),
           margen_dom_rect_read_only_x(r), margen_dom_rect_read_only_y(r));
    margen_dom_rect_release(rect);
}
```

```rust
let rect = element.get_bounding_client_rect()?;
println!("{} x {} at ({}, {})", rect.width(), rect.height(), rect.x(), rect.y());
```

### `element.classList.add("a", "b")`

```webidl
// Element.idl
[SameObject, PutForwards=value] readonly attribute DOMTokenList classList;
// DOMTokenList.idl
[CEReactions=Needed] undefined add(DOMString... tokens);
```

```c
margen_dom_token_list* list = margen_element_class_list(element);   /* new reference */
margen_str tokens[] = { { "a", 1 }, { "b", 1 } };
margen_status status = margen_dom_token_list_add(list, (margen_str_slice) { tokens, 2 });
if (status == MARGEN_INVALID_CHARACTER_ERR) {        /* a token contained whitespace */
    margen_string message = margen_last_error_message();
    fprintf(stderr, "%s\n", message.data);
    margen_string_free(message);
}
margen_dom_token_list_release(list);
```

```rust
element.class_list().add(&["a", "b"])?;
```

### `target.addEventListener("click", listener, { once: true })`

```webidl
// EventTarget.idl
undefined addEventListener([AtomString] DOMString type, EventListener? listener,
                           optional (AddEventListenerOptions or boolean) options = false);
// AddEventListenerOptions.idl
dictionary AddEventListenerOptions : EventListenerOptions {
    boolean passive; boolean once = false; AbortSignal signal; };
```

```c
static void on_click(void* user_data, margen_event* event) {
    margen_string type = margen_event_type(event);
    printf("%s on %s\n", type.data, (const char*)user_data);
    margen_string_free(type);
}

margen_event_listener* listener = margen_event_listener_new(on_click, "button", NULL);

margen_add_event_listener_options options;
margen_add_event_listener_options_default(&options);
options.once = true;

margen_add_event_listener_options_or_bool arg = {
    .tag = MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_ADD_EVENT_LISTENER_OPTIONS,
    .value.add_event_listener_options = &options,
};
margen_event_target_add_event_listener(margen_element_as_event_target(button),
                                       (margen_str) { "click", 5 }, listener, &arg);
margen_event_listener_release(listener);   /* the target keeps it alive while attached */
```

`options` is an optional union, so it is passed by pointer and `NULL` means the default (`false`). The listener runs on the document thread when the host delivers a click (through `pagerun`) or when code calls `dispatchEvent`.

```rust
let listener = EventListener::new(|event: &Event| println!("{} on button", event.type_()));
button.add_event_listener("click", Some(&listener),
    Some(&AddEventListenerOptionsOrBool::AddEventListenerOptions(
        AddEventListenerOptions { once: true, ..Default::default() })))?;
```

### `new MutationObserver(callback).observe(target, { childList: true, subtree: true })`

```webidl
callback MutationCallback = undefined (sequence<MutationRecord> mutations, MutationObserver observer);
interface MutationObserver {
    constructor(MutationCallback callback);
    undefined observe(Node target, optional MutationObserverInit options = {});
    undefined disconnect();
    sequence<MutationRecord> takeRecords();
};
```

```c
static void on_mutations(void* user_data, margen_mutation_record_slice records,
                         margen_mutation_observer* observer) {
    for (size_t i = 0; i < records.len; i++) {
        margen_string type = margen_mutation_record_type(records.items[i]);
        printf("mutation: %s\n", type.data);
        margen_string_free(type);
    }
}

margen_mutation_observer* observer = NULL;
margen_mutation_callback callback = { .invoke = on_mutations, .user_data = NULL, .free_user_data = NULL };
margen_mutation_observer_new(document, callback, &observer);

margen_mutation_observer_init init;
margen_mutation_observer_init_default(&init);
init.child_list = true;
init.subtree = true;
margen_mutation_observer_observe(observer, margen_element_as_node(root), &init);
/* ... mutate the tree; the records arrive when the host runs pending work ... */
margen_mutation_observer_disconnect(observer);
margen_mutation_observer_release(observer);
```

The callback is called when the engine performs its microtask checkpoint, which in Margen is part of the host's "run pending work" call: records are delivered in batches, after the mutations, never in the middle of a DOM call, exactly as in a browser.

```rust
let observer = MutationObserver::new(&document, |records: &[MutationRecord], _observer: &MutationObserver| {
    for r in records { println!("mutation: {}", r.type_()); }
})?;
observer.observe(&root, Some(&MutationObserverInit {
    child_list: true, subtree: true, ..Default::default() }))?;
```

## 23. What is skipped, and why

The generator never drops a member silently: everything it does not generate is listed in COVERAGE.md with one of these reasons.

| Reason | Example | Why |
|---|---|---|
| Event handler attribute | `element.onclick` | An `EventHandler` attribute is a JavaScript function stored in a property. Use `addEventListener`. |
| JavaScript-only type | `any`, `object`, `ArrayBuffer`, typed arrays, `record<K, V>` of `any` | No JavaScript values exist; members that need them (`toJSON`, `getKeyframes`) are skipped until a typed equivalent is designed. |
| Promise | `animation.finished`, `CSSStyleSheet.replace` | See [section 14](#14-promise-returning-members). |
| Feature compiled out | `[Conditional=FULLSCREEN_API]` | The engine is built without it. |
| JavaScript-only context | `[CallWith=CurrentGlobalObject]` | The member needs the JavaScript global object. |
| Custom binding without an override | `[CustomGetter]` members | WebKit implements these with JavaScript-specific C++; each needs a hand-written C++ body before it can be generated. |
| Type outside the bound set | `document.defaultView` (`Window`), `document.fonts` (`FontFaceSet`) | The type belongs to an API that is not in the bound set. |
| Per-property CSS shortcut | `style.backgroundColor` | WebKit generates these at build time from its CSS property list; they are equivalent to `getPropertyValue`/`setProperty` with the property name, which are generated. |
| Not implemented by the engine | `AbortSignal.timeout`, `Document.parseHTMLUnsafe` | WebKit's IDL still declares them, but their C++ went with parts of WebKit Margen removed. The generator keeps an explicit list, checked by compiling the glue against WebCore's headers. |
