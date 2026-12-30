# Web APIs as a C ABI: the bindings design

Margen has no JavaScript engine, yet the web APIs (DOM, CSSOM, events, selection, observers, animations; the list is in the [README](CRATES.md#web-apis-in-any-language)) must be callable from Rust, Python, Go, C#, Swift, Node and anything else that can call C, with the same names and the same behaviour they have in a browser. This document is the design of that layer: how each WebIDL construct becomes a C function, how lifetimes, strings, errors and callbacks work, how the result is split across the crates, and how other languages sit on top.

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
- **Dictionaries returned** (rare: Web Animations' `getTiming()` and `getComputedTiming()`) use a second struct, `margen_<dict>_result`, whose strings and handles are owned; `margen_<dict>_result_clear` releases them. Where the IDL says that the result can be null (`getPathSegmentAtLength()`), a null dictionary is a struct of zeros: a string that every one of these dictionaries has, such as `type`, has a null `data` there. The other languages return their own null.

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

**The times of animations** are such a union, `(unrestricted double or DOMString)?`: a number of milliseconds, or the text of a percentage (`"25%"`) on a scroll-driven timeline, where the web has an object of the CSS Typed OM. The offset of a keyframe is a number from 0 to 1, or the text of a place in a range (`"entry 25%"`). A range is text (`"entry 25%"`), and `startOffset` and `endOffset` of a `ViewTimeline` are pixels. [DECISIONS.md](DECISIONS.md), "animtimeline in a Window", says why.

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

- **Thread.** A callback runs on the thread whose call caused it ([section 18](#18-threading)), synchronously, from inside an engine call: `dispatchEvent`, an input event the host delivered, or the host's "run pending work" call that delivers mutation records, resize and intersection observations and animation frames.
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

A promise-returning member takes a **completion** struct. The returned status reports only immediate failures (the synchronous part of the algorithm). Later, on the document thread, the engine calls `settle` exactly once: with `MARGEN_OK` and the value when the promise would resolve, or with the error status when it would reject (the message is the last error during the call). Then `free_user_data` runs. (Not bound yet: [section 18](#18-threading) says why.) Languages map this onto their own futures (`async` in Rust, C#, Swift, Python; a channel in Go; a `Promise` in Node).

**The two promises of an animation need no completion.** `ready` and `finished` depend only on the state of the animation, and that state changes only while a call runs: `advance`, or a member of the animation. So the Python and Bun packages make them (`AnimationFuture`, a `concurrent.futures.Future` that can also be awaited, and a `Promise`) and settle them after each such call from `pending` and `playState`. The engine has no part in it. Rust, C and C++ ask for the state or listen for the `finish` event.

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

- Interface `HTMLInputElement` becomes `margen_html_input_element`. Names are split into words at case changes, keeping acronyms together (`HTMLInputElement` is `html` `input` `element`, `getBoundingClientRect` is `get` `bounding` `client` `rect`, `innerHTML` is `inner` `html`, `baseURI` is `base` `uri`). `SVG` at the start is always a word of its own (`SVGFEBlendElement` is `svg` `fe` `blend` `element`). The words are then joined with `_` in lower case.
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
| `svg` | `margen/svg.h` | `svgdom` | The SVG DOM: `SVGElement` and the interface of every SVG element, the animated attributes (`SVGAnimatedLength`, `SVGAnimatedTransformList` and the others) and their values, `SVGMatrix`, `SVGPoint`, `SVGPathSegment`, `document.rootElement` |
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

**Types outside the bound set.** WebKit's IDL also describes `Window`, `Navigator`, `FontFaceSet` and other APIs that are not in the bound set. Members that mention them are skipped and listed in COVERAGE.md with the type that caused it.

## 18. Threading

The engine is single-threaded: WebCore and WebKit's WTF belong to one thread, the **document thread**. The library hides that. **Any thread may call any function**, and the result is the same as a call from the document thread.

- **Which thread is the document thread.** By default the library starts a thread of its own on first use (`margen_init()`, which a `Window` calls for you; the host never has to). So every thread of your program, its main thread and the one that made the window included, is "another thread": its calls are handed over. A program that uses Margen from one thread only can make that thread the document thread with `margen_init_document_thread()`, called before anything else (C and C++; first caller wins): its calls are then direct, and calls from other threads fail with `InvalidStateError`, because there is no thread for them to be handed to. `margen_is_document_thread()` tells whether the calling thread is it.
- **Every function is the same on every thread.** Each exported function starts with a check (`MARGEN_ON_DOCUMENT_THREAD`, written into the glue by margen-bindgen). On the document thread it falls through and the call is direct: 4 ns of overhead. On another thread the whole call is handed to the document thread, the caller waits, and the result, the status and the last error come back to the caller as if it had made the call. The last error stays per calling thread. The same holds for `retain`, `release`, the `*_clear` and `*_free` functions that release handles, and the test counters. If the library cannot run the call (no document thread, or the program is shutting down) a function returns `MARGEN_INVALID_STATE_ERR`, zero, `false` or `NULL`, as its type allows, and never crashes or touches a document from the wrong thread.
- **Callbacks run on the thread whose call caused them,** while that call waits. `dispatchEvent` on a goroutine, a Python thread or a Tokio task runs the listener on that goroutine, thread or task, and the listener may call the library again (a nested call is handed over the same way). This is why a language runtime never sees a callback arrive on a thread it did not call from: bun:ffi's `JSCallback`, CPython's ctypes callbacks and Go's exported functions all keep working. The user data of a callback is freed by the same rule, on the thread whose call dropped the last reference.
- **What not to wait for.** While a listener or a batch function runs, the engine is busy with the call that started it. Do not make it wait for another thread that is calling the library, or for a lock such a thread holds: the two would wait for each other. That includes blocking on an async variant from inside a listener (`element.GetAttributeAsync("id").Result` in C#), because the variant makes its call on another thread. Calling the library directly from a listener or a batch is always fine.
- **Many calls, one hop.** A hand-over costs microseconds (see [Cost of a call](#cost-of-a-call)), so a program that makes thousands of calls runs them as a batch: `margen_run_on_document_thread(job, context)` runs `job` on the document thread, waits for it, and every call the job makes is direct; callbacks the job causes run on the document thread too. `window.batch(fn)` is this in Rust and C++ (`Window::batch`) and Python (`window.batch`). A JavaScript function cannot run on the engine's thread, so Node and Bun have no `batch`. `margen_post_to_document_thread(job, context)` queues a job without waiting (on a document thread the program chose itself there is no queue, and the job runs at once).
- **Releasing from any thread.** A wrapper dropped on a finaliser thread releases through the same hand-over, so garbage-collected languages need no queue of their own. The exception is Python: its cycle collector runs finalisers on whichever thread happens to allocate, which may hold a lock that a listener is waiting for, so what the collector finds is queued by the package and released by the next call. In the other languages, do not make a listener or a batch wait for finalisers to finish (`GC.WaitForPendingFinalizers()` in C#). `margen_release_later(handle, release_function)` and `margen_drain_release_queue()` remain for a host that must not wait, such as a finaliser that cannot block: the release is queued without waiting and runs when anything drains the queue (on the document thread, from any thread's call to the drain).
- **Order.** The document thread runs one call at a time, so concurrent callers are serialised in the order their calls arrive; two threads that change the same element see each other's changes whole, never half. The library does not make a sequence of calls atomic: for that, use a batch.
- **In each language.** What "any thread" and "async" mean is the language's own:

  | Language | Calls from any thread | Async variant |
  |---|---|---|
  | Rust | handles are `Send` and `Sync`; `window.batch` | none (no `async fn` wrappers yet) |
  | C, C++ | plain calls from any thread; `margen_run_on_document_thread`, `Window::batch` | none (`margen_post_to_document_thread` queues a job) |
  | Python | the GIL is released while a call waits, so threads and asyncio work as with any blocking call; `window.batch` | `await element.append_child_async(child)`, `await window.batch_async(f)` and `await margen.run_async(f)` run on one worker thread, in the order started |
  | Go | an ordinary call from any goroutine; a call that reports an error keeps its goroutine on one OS thread until it has read the error, so the error is its own | none (a goroutine blocks without cost) |
  | C# | plain calls from any thread, and across an `await`; `Dispose` and the finaliser release at once | `<Name>Async` returns a `Task`; `Library.RunAsync` runs several calls in one task. One worker thread runs them in the order started, and the caller's continuation never runs on it |
  | Swift | plain calls from any thread or task; every wrapper is `Sendable` | an `async` overload of every operation runs on the `Engine` actor; `Engine.shared.run { ... }` runs several |
  | Node, Bun | plain calls from any JavaScript thread (each Node worker loads the addon on its own) | `<name>Async` returns a promise and `runAsync(fn)` runs several calls in one turn. The call runs in a later turn of the event loop, in the order started, and still blocks the thread while the engine works: it gives the event loop turns, not parallelism |

  Go has no async variant on purpose: a goroutine that waits costs almost nothing, and a call is an ordinary blocking call.
- **Not done.** A promise returned by an engine call that settles later, on no caller's thread (the `settle` completions of [section 8](#8-callbacks-and-callback-interfaces)), has no waiting thread to run on; those members are not bound yet. The async variants above wait for the hand-over on a worker thread; a future that the engine thread completes by itself (`margen_post_to_document_thread` and a callback on a foreign thread) is not bound, nor are Rust `async` wrappers. What is left is in [STUBS.md](STUBS.md#threads-and-concurrency-2026-12-22).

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
- **Their runtime module is still their own.** The wrappers use a small `runtime` module of their own (status checks, string conversion, `DomException`) over the C functions of `margen/abi.h`. `margen-abi` has its own Rust layer (`Handle<I>`, `Str`, `OwnedString`, `check`, callback helpers) for the same job. The crates that compile the generated groups (`domtree`, `markdom`, `cssstyle`) link `margen-abi` since 2026-12-22, but the generated modules still use their own `runtime`, so that the generator's tests can check the wrappers without building any C++; moving them onto `margen-abi`'s layer is listed in [STUBS.md](STUBS.md#bindings-on-the-real-engine-2026-12-22).

### Supported languages (decided 2026-12-21)

Margen supports five languages: **Rust, C, C++, Python and Bun**. Each is built, tested against the real engine and released with every version. C++ is a header-only C++20 layer over the C API (RAII handles, `margen::DomException`, `std::string_view` in and `std::string` out), so it costs nothing over C. Node, Go, C# and Swift bindings exist in `bindings/` from earlier work but are not supported yet: they are kept building, and are not released or promised until they are added to this list.

### The public API (decided 2026-12-21)

The API is the web's. You create the one object a browser gives a page, `Window`, passing it the content, its settings and the engines you chose; from then on everything is the standard DOM and CSSOM. Everything that produces output from a laid-out document (a display list, pixels, the box tree) is a separate function you call on a window or an element.

```python
from margen import Window
from margen.cssstyle import Style
from margen.boxlayout import Layout
from margen.paintlist import record
from margen.pixpaint import rasterize

window = Window(
    html="<!doctype html><article class=card><h1>Hello</h1><a href=leo>Profile</a></article>",
    content_type="text/html",
    base_url="https://example.com/users/",
    width=1280, height=720, device_pixel_ratio=2,
    media_type="screen", color_scheme="dark",
    engines=[Style(), Layout()],              # leave out for the DOM only
)
doc = window.document
card = doc.query_selector(".card")
print(card.query_selector("a").href)          # https://example.com/users/leo
card.class_list.add("active"); card.dataset["status"] = "online"
print(window.get_computed_style(card).width, card.get_bounding_client_rect().width)

display_list = record(window)                 # or record(card) for one element
image = rasterize(display_list, scale=2)
image.save("page.png")
```

```ts
import { Window } from "margen";
import { Style } from "margen/cssstyle";
import { Layout } from "margen/boxlayout";
import { record } from "margen/paintlist";
import { rasterize } from "margen/pixpaint";

const window = new Window({ html, baseURL: "https://example.com/users/", width: 1280, height: 720,
                            engines: [new Style(), new Layout()] });
const card = window.document.querySelector(".card")!;
card.getBoundingClientRect();
await Bun.write("card.png", rasterize(record(card), { scale: 2 }).toPNG());
```

```rust
use margen::{Window, WindowInit};
use margen_cssstyle::Style;
use margen_boxlayout::Layout;

let window = Window::new(WindowInit {
    html: html.into(), base_url: "https://example.com/users/".into(),
    width: 1280, height: 720,
    engines: vec![Style::new().into(), Layout::new().into()],
    ..Default::default()
})?;
let card = window.document().query_selector(".card")?.unwrap();
card.get_bounding_client_rect();
let png = margen_pixpaint::rasterize(&margen_paintlist::record(&card)?, 2.0)?.to_png();
```

**Rules**

- **Names follow each language's convention for the web's names:** snake_case in Python (`query_selector`, `text_content`, `inner_width`, `device_pixel_ratio`; PEP 8, so linters stay quiet) and Rust; exactly the web's in JavaScript (`querySelector`); `margen_<interface>_<member>` in C. Attributes are properties in Python and JavaScript.
- **`Window` is the only constructed document object.** Its init takes the content (`html` or `url`, `content_type`, `base_url`), the settings (`width`, `height`, `device_pixel_ratio`, `media_type`, `color_scheme`, `fonts`, `user_style_sheets`, a clock) and `engines`. It has the web's window members (`document`, `inner_width`, `get_computed_style`, `match_media`, `request_animation_frame`, ...) and `doc.default_view is window`. A document on its own is the web's `Document.parse_html_unsafe(html)`.
- **Loading is an engine too** (decided 2026-12-21, see DECISIONS.md, "the engine's loader asks the host"): `Load(hook, cors=True, csp=True)` in `engines` gives the page's own style sheets, fonts and images through the host's `hook(request) -> response`. `window.loaded()` waits for them (`await window.loaded_async()` in Python's asyncio, a promise in JavaScript, `poll_loaded()` for an event loop in Rust, C and C++). The hook runs on the thread that waits, never while the engine is busy, and may answer later. Without `Load` nothing loads but `data:` URLs and inline style; scripts are never run. The user's guide is [LOADING.md](LOADING.md).
- **You list the engines you want; the window checks the list.** The live document's engines are `Style()` (computed styles, from `margen-cssstyle`), `Layout()` (geometry, from `margen-boxlayout`), `Animations()` (animations and transitions, from `margen-animtimeline`) and `Load()` (the page's own files, above), with more as crates arrive. Each is constructed on its own, in any order. A missing lower engine is an error at construction that says what to add: `Layout needs Style: add margen.cssstyle.Style() to engines`. No engines means DOM only. A member whose engine is not in the list raises the web's `NotSupportedError`, naming the engine and its package.
- **Output is separate functions that take a window or an element.** `margen.boxlayout.boxes(window_or_element)` gives the box tree; `margen.paintlist.record(window_or_element)` gives a display list; `margen.pixpaint.rasterize(display_list, scale=...)` gives pixels. Each needs a window whose engines include `Layout`, and says so if not. A display list is a handle to native data: passing it from `record` to `rasterize` crosses into native once each, and it becomes Python or JavaScript objects only if you iterate it. You can draw a display list or box tree with your own renderer instead of `rasterize`.
- **Margen-only additions on `Window` are few:** `advance(ms)` (time) and `pointer(...)`, `key(...)` (input). Time stands still until the program calls `advance`: no timer and no thread moves it. One call is one frame, and `advance(0)` applies what the program did without moving the time. Style and layout are not replaceable: their interfaces are large and change with the engine. What you can replace is at the edges: the loader's hook (the `Load` engine), fonts and the clock in; the display list or box tree out.
- **The engines talk to each other inside native code.** Passing them to `Window` crosses into native once each; after that, a call such as `get_bounding_client_rect()` crosses once in and once out, whatever style and layout work it causes.
- **Errors** are the web's `DOMException` (a subclass per name in Python, with the DOM's `SyntaxError` as `DOMSyntaxError`; `Result<T, DomException>` in Rust). Null is `None`, `null`, `Option`.
- **Threads:** any thread may call anything, on any window and any object from it ([section 18](#18-threading)).
  - There is one engine thread per process. Margen starts it, and all windows share it, so windows used from different threads do not run in parallel: the engine runs one call at a time.
  - A call from any of your program's threads, the one that made the window included, is handed to the engine thread and waits for its result (a few microseconds, plus the calls ahead of it). `window.batch(fn)` (Rust, C++, Python) runs many calls in one hop.
  - A callback runs on the thread whose call caused it, and may call the library. It must not wait for another thread that is calling the library, for a lock such a thread holds, or for an async variant to finish: the engine is busy until the callback returns, so the two would wait for each other. The same holds inside a batch.
  - Rust handles are `Send + Sync`, and the closures given to the engine must be `Send`. In JavaScript every thread, the main one or a worker, has windows of its own; a document cannot be passed between workers.
- **Callbacks** (event listeners, the `Load` engine's hook) are plain functions, and a load hook may also be a coroutine function in Python or return a promise in JavaScript; an exception inside one is reported and never reaches the engine: to `sys.unraisablehook` in Python, and in JavaScript to `console.error` or the function given to `setCallbackErrorHandler`.
- **There is no current page,** so a constructor or a static function that a browser runs in the page's document takes the document first: `Range(document)`, `CSS.supports(document, "color", "red")`, in every language.
- **Lists are lists.** `NodeList`, `HTMLCollection`, `CSSRuleList` and the others can be indexed and looped over, in Python (`len(card.children)`, `card.children[0]`) and in JavaScript. What the web also reaches by name (`form.elements.q`) is `named_item("q")`; `dataset` can be read and written by name.
- **Typed:** `.pyi` stubs and TypeScript declarations are generated from the same WebIDL (the TypeScript shapes match `lib.dom.d.ts`).
- **One package per language, one module per crate.** `margen` holds the `Window` and the DOM, and an engine is a module named after its crate: `margen.cssstyle` in Python, `margen/cssstyle` in JavaScript. (The first design had one package per crate. The library is one file, so a release is one package: [DECISIONS.md](DECISIONS.md), "2026-12-22: distribution".)

**Speed: every call as close to a plain function call as the language allows**

| Language | Target per call | How |
|---|---|---|
| Rust, C, C++ | a direct call | Same process, no conversion. C++ wrappers are inline over the C ABI. |
| Python | 30 to 40 ns | A compiled module that `margen-bindgen` writes in C from the WebIDL: the fast calling convention, attributes as type slots. The interpreter lock is released for heavy calls (parsing, serializing, styles, layout) and for every call that waits for the engine's thread, never for a cheap getter on that thread (reading `innerHTML`, `textContent` or a size does release it). Free-threaded Python 3.13t is supported, through `ctypes`. One wheel per platform for every CPython version ([why C and not PyO3](DECISIONS.md#2026-12-24-pythons-fast-calls-are-c-on-the-stable-abi-and-bun-makes-fewer-calls)). |
| Bun | 10 to 20 ns | `bun:ffi` compiles each binding to a direct call; numbers and handles pass as plain values, strings as pointer and length. A few lines of C that Bun compiles when the package loads make several calls of the library in one. |
| Node | 20 to 40 ns | A Node-API addon; hot getters use V8 Fast API calls where Node exposes them. |

Where they stand (2026-12-24), for a simple getter and without the hand-over: all but Node, which has only a first part of the API, meet the target. Reading a number takes 9 ns in C, 30 ns in Python and 29 ns in Bun, so the languages add 21 and 20 ns; on a slower runner it was 29 ns in Python and 24 ns in Bun, just over its target. A string adds 21 ns in Python and 65 ns in Bun, which has to copy it into a JavaScript string. In a Bun program the hand-over to the engine's thread always comes on top, some microseconds. All measurements are in [bindings/README.md](../bindings/README.md#cost-of-a-call), and what is left in [STUBS.md](STUBS.md#calls-from-python-and-bun-2026-12-24).

The same four techniques apply in every language with wrappers:
- **One wrapper per node:** the native node keeps its wrapper, so the same node is always the same object (`is` and `===` work) and nothing is allocated on repeat access.
- **Strings without re-encoding:** WebKit keeps Latin-1 or UTF-16, as do CPython and JavaScript engines, so strings are copied straight across; common names (tags, CSS properties) are interned.
- **Bulk data in one crossing:** `boxes()`, node lists, `displayList()` and pixels cross once as a buffer (the buffer protocol in Python, an `ArrayBuffer` in JavaScript), readable from numpy or typed arrays.
- **No thread hop on the engine's thread.** Calls inside `window.batch` are direct. A call from any other thread costs a hand-over of a few microseconds, far above the targets in this table ([section 18](#18-threading)).

### Documentation

The API documentation for the five supported languages is built from one shared source by
[`margen-docgen`](../crates/internal/margen-docgen/README.md): the WebIDL and this generator's plan give the
signatures and availability, the descriptions in [`docs/reference/`](reference/README.md) give the words (one file
per interface, written once, with examples in the web's notation shown in each language), and
[`docs/site/`](site/README.md) holds the guides and the site's theme. The site is published from `main` to
[GitHub Pages](https://daftscientist.github.io/margen/). The same descriptions become the comments editors show:
`margen-docgen editor` writes `docs.json` (keyed by C function, for rustdoc comments on the Rust wrappers), Python
`.pyi` stubs with docstrings, TypeScript declarations with JSDoc, and C and C++ headers with Doxygen comments, into
`crates/internal/margen-docgen/generated/editor/` for the bindings to use. A change to the naming rules above is a
change to the generator's tests in `crates/internal/margen-docgen/tests/signatures.rs` too.

## 21. Other languages

Every other language binds the C ABI. For Python and Bun, `margen-bindgen` writes the whole API, with its types (`.pyi`, `.d.ts`), from the same definitions as the headers; the description it works from is also written to `crates/margen/webapi/api.json`, for tools and for other languages. The headers are designed so that each language's standard FFI can consume them:

| Language | Mechanism | Notes |
|---|---|---|
| Python | A compiled module and `ctypes`, both generated by `margen-bindgen` | A class per interface, whose object holds one reference and releases it when it is collected; one Python object per engine object; properties for attributes; `DOMException` subclasses per code; keyword arguments for an options dictionary; one function pointer per kind of callback, with a number as user data that names the Python callable in a table until `free_user_data`. Every member exists in `web.py`, through `ctypes`. Where the module `margen._native` is present (`bindings/python/native`, C on Python's stable ABI, so one build serves CPython 3.10 and later), it takes the place of the members whose arguments and results are plain values, and hands every call that is not plain back to `web.py`: conversions and error messages are written once. The free-threaded build and Python 3.9 use `ctypes` alone. The struct layouts are generated from the same description as the headers and checked against them (`bindings/layout/check.py`); the compiler checks the module against the headers themselves. |
| Go | `cgo` | Ordinary calls from any goroutine (a call that reports an error keeps its goroutine on one OS thread until it has read the error); `runtime.SetFinalizer` releases the handle; callbacks through exported Go functions and `cgo.Handle` as user data. |
| C# | P/Invoke (`LibraryImport` source generator) | One wrapper class per interface with `Dispose` and a finaliser that release the handle (the finaliser runs on its own thread; the hand-over makes that safe), and a `Task` variant of every operation; callbacks through `UnmanagedCallersOnly` functions and `GCHandle` user data. |
| Swift | The headers as a Clang module (`module.modulemap`) | Final `Sendable` classes wrapping the handle, `deinit` releases; `throws` for status-returning functions, and an `async` overload of each on an `Engine` actor; closures boxed with `Unmanaged` as user data. Swift's C++ interop is not needed. |
| JavaScript on Bun | `bun:ffi` (`dlopen`), generated by `margen-bindgen` | Nothing to compile, and it works in a `bun build --compile` executable. `bun:ffi` has no structs by value, so a `margen_str` argument is passed as its two words, which is how the platform conventions pass such a struct (registers on x86-64 System V and AArch64, a pointer to a copy on Windows). A `margen_string` result is read by a few lines of C that Bun's own compiler compiles in memory when the package loads: they call the function, copy the text into a JavaScript buffer and free the string, in one foreign call. The same C asks what class a node has in the hand-over of the call that returned it. Bun finalises objects on the thread that made them, and each collected wrapper gives back its last reference in a call of its own from that thread, because the engine frees the object's listeners on the thread of that call. Only extra references to an object that stays are given back together. Callbacks are `JSCallback`s through one shared function and an id as user data. Dictionaries and unions are byte buffers laid out as the headers say. |
| JavaScript on Node | N-API addon (or `koffi`) | Wrappers created with `napi_wrap`, released in the finalizer on whichever thread runs it; the addon keeps its state per Node environment, so every worker thread can load it; callbacks run on the calling thread, so no `napi_threadsafe_function` is needed. |

Common rules for all of them: leave the engine thread to the library; free every owned string and array with its free function; never let an exception or panic unwind through a callback; treat unknown enumeration values as unknown; check `margen_abi_version()` at load.

Two checks keep the languages equal. [`bindings/parity/check.py`](../bindings/parity) reads what the package of each of the five languages exposes and compares it with `api.json`, member by member: one that is missing fails the build unless `bindings/parity/reasons.json` says why. The two [conformance suites](../bindings/conformance/README.md) then run the same cases in all of them.

One JavaScript package, `margen`, serves both runtimes. The runtime is chosen when the library loads: Bun uses `bun:ffi` and has the whole API, Node uses the addon and has a small first part of the DOM (made from `bindings/templates/node`), and `MARGEN_BACKEND` overrides the choice.

### Cost of a call

A call from a binding into the library costs the foreign call itself plus the work the binding does around it. Every binding is built so that most of that work happens once, and so that a program can keep the number of crossings small:

- **One crossing per call.** A web API call is one C function call, with no second call to read a result: values come back as the return value or through a pointer argument, and an owned string comes back with its length. (The exception is errors, which read the last error only after a call failed.) An object that a program sees for the first time needs its class as well: Python's compiled module and Bun ask for it in the same hand-over as the call that returned it, unless that call can run a listener.
- **One hop when the caller is not on the document thread.** A call made on the document thread (inside a batch, or in a program that gave the engine its main thread) is direct, with no queue, message or lock. A call from any other thread is handed over: it costs microseconds, not nanoseconds (the table below has the measurements), so a program that makes many calls puts them in a `batch`. Releasing a wrapper that a garbage collector finalises elsewhere is the same hand-over (what Python's cycle collector finds waits for the next call instead).
- **Strings are converted once.** A string is encoded to UTF-8 on the way in and decoded on the way out, once each, with its length, never scanned for a terminator. A result that is only handed back (a node's `id` passed to `setAttribute`) is still converted twice; keep a value in the language if it is used often.
- **Batch coarse-grained calls.** What a binding cannot remove is the crossing, so prefer one call that does a lot (`element.innerHTML = markup`, `setAttribute` once with the whole value, `classList.add("a", "b")`) to many calls that each do a little, and read a value once instead of in a loop.

`bindings/bench.py` measures four things in every language against the test double (a no-op call, a string round trip, retaining and releasing a handle, and a callback), so the cost of the binding is seen apart from the engine's own work. `bindings/bench.py --engine LIBRARY` measures eight calls that programs make all the time in C, Python and Bun on the real engine, with and without the hand-over. The results and the machine they were taken on are in [bindings/README.md](../bindings/README.md#cost-of-a-call).

## 22. Worked examples

### `element.getBoundingClientRect()`

```webidl
// Element+CSSOMView.idl
DOMRect getBoundingClientRect();
// DOMRectReadOnly.idl
readonly attribute unrestricted double x; /* ... y, width, height, top, right, bottom, left */
```

The operation is declared in `Element+CSSOMView.idl`, so it is in the `cssom_view` group, exported by `boxlayout`. It works in a window whose engines are `Style` and `Layout`; without `Layout`, or for a document the engine cannot lay out yet, it fails with `NotSupportedError` and says why. Every member that reads geometry can fail this way, so its C function returns a `margen_status`, attributes (`offsetTop`, `clientWidth`) included.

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

`options` is an optional union, so it is passed by pointer and `NULL` means the default (`false`). The listener runs when the host delivers a click (through `pagerun`) or when code calls `dispatchEvent`, on the thread that made that call.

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
