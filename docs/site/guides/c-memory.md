---
title: Memory in C
order: 9
summary: C is the hard one. Every handle and string is yours to release; the exact rules, a checklist, and how to find leaks.
languages: c
---

**C is the hard one.** In every other language Margen frees things for you. In C nothing is freed for you:

- **Every handle you are given is yours.** You must release it, exactly once, with its release function
  (`margen_element_release`, `margen_document_release`, and so on).
- **Every string you are given is yours.** You must free it, exactly once, with `margen_string_free`.
- **Errors are status codes, and you must check them.** A call that fails returns a code other than `MARGEN_OK`, and
  nothing else happens: no exception, no exit. If you do not check, your program carries on with whatever was in the
  out-parameter.
- **A leak or a double release is your bug.** Forget a release and the memory is never returned; release twice and
  the program may crash, now or much later, somewhere unrelated.

If you can use C++, use it: [the C++ API](https://daftscientist.github.io/margen/cpp/guides/getting-started.html) is a header-only layer over this one,
it costs nothing extra, and its handles release themselves, its strings are `std::string` and its errors are
exceptions. If you need C, read this page, follow the checklist, and run your tests under AddressSanitizer or
Valgrind as shown at the end.

## The rules

### Handles

A handle (`margen_element*`, `margen_node_list*`, ...) owns one reference to an engine object, which is reference
counted.

1. **A handle a function returns is a new reference.** You own it, and you release it exactly once. That holds for
   getters too, even ones that return the same object each time: `margen_element_class_list` called twice gives you
   two references to one list, and you release both.
2. **A handle you pass in is borrowed.** The function does not take your reference and does not release it. It is
   still yours afterwards.
3. **Release with the handle's own release function, or the release function of any interface it inherits from.**
   `margen_element_release(e)` and `margen_node_release(margen_element_as_node(e))` are the same operation: do one
   of them, once.
4. **Casts are not references.** `margen_element_as_node(e)` gives the same pointer typed as a node. It adds no
   reference, so you do not release it separately.
5. **`NULL` is always safe to release**, and releasing it does nothing, like `free(NULL)`. Initialise every handle
   variable to `NULL` and you can release them all on the way out, whatever happened.
6. **A second owner needs a second reference.** If you store a handle somewhere that outlives your own use of it, call
   `margen_<interface>_retain` and release that reference when the store is done with it.
7. **Releasing never destroys an object in use.** A node in a document is kept alive by its parent; a listener by the
   target it is registered on. Releasing your reference only means *you* stop keeping it alive. So a handle never
   dangles while you hold it, even if the node is removed from the document.
8. **Release from any thread.** A release is a call like any other: from a thread of yours it is handed to the
   window's thread and waits. Where you must not wait, such as in a finaliser, use `margen_<interface>_release_later`,
   which queues the release until `margen_drain_release_queue()` runs it (see [Threads](threads.md)).

### Strings

9. **A `margen_string` you are given is yours.** Free it exactly once with `margen_string_free`. It is UTF-8, its
   length is `len`, and it also ends with a NUL so you can print it with `%s`. A null string (for a nullable value
   that is null) has `data == NULL`; freeing it does nothing.
10. **A `margen_str` you pass in is borrowed** for the duration of the call: Margen copies what it needs and never frees
    it. `margen_str_from_cstr("...")` makes one from a NUL-terminated string; a `margen_str` does not need a NUL.
11. **The last error's name and message are strings you free too** (`margen_last_error_name`,
    `margen_last_error_message`). `margen_status_name(status)` is the exception: a static string you must not free.

### Lists, unions and dictionaries

12. **An array you are given is yours, with everything in it.** Free it once with its `_free` function
    (`margen_string_array_free`, `margen_node_array_free`, `margen_u8_array_free`): that frees each string or
    releases each handle in it, then the array. Do not release the items yourself as well.
13. **A union result** (a `..._result` struct with a `tag`) owns the string or handle it holds, if any. Release it with
    its `_clear` function.
14. **Slices you pass in are borrowed**, like strings: the array and its items stay yours.
15. **Dictionaries you pass in are borrowed.** Initialise each with its `_default` function first, then set the
    members you need: the defaults are the web's, and `struct_size` lets the library check the layout.

### Results and errors

16. **Results come back through out-parameters, written only on success.** If a call fails, the out-parameter is left
    as you set it. That is why every out-parameter should start as `NULL` (or `{ NULL, 0 }` for a string): the
    cleanup code can then release it without asking whether the call got that far.
17. **Check every status.** `MARGEN_OK` is 0; anything else is an error, and `margen_last_error_message()` says what
    went wrong. Read it before the next call that might fail on the same thread.
18. **Functions that cannot fail return their value directly.** The reference says, for every function, whether it can
    fail, what it returns and who owns it.

### Callbacks

19. **The engine owns a callback's `user_data` from the call on.** It calls `free_user_data(user_data)` exactly once,
    when it lets go of the callback, and also if the call you passed it to fails. Do not free `user_data` yourself.
20. **A callback's arguments are borrowed** for the duration of the call. Retain a handle to keep it after the
    callback returns.
21. **A listener handle is a handle.** `margen_event_listener_new` gives you a reference: release it when you no longer
    need it yourself. A target it is registered on keeps its own reference.
22. **Cycles through `user_data` leak.** If a listener's `user_data` holds a reference to the node it listens on, the
    node keeps the listener and the listener keeps the node, and reference counting cannot free either. Hold no
    reference in `user_data` to the target, or remove the listener when you are done.

## The checklist

Before you call a function, look at its reference entry, then:

- [ ] Every handle variable starts as `NULL`; every string as `{ NULL, 0 }`; every array as `{ NULL, 0 }`.
- [ ] Every function that returns a `margen_status` has its status checked, and a failure jumps to the cleanup code.
- [ ] Every handle returned or written to an out-parameter has exactly one `_release` on every path out of the
      function, including the error paths.
- [ ] Every `margen_string` has exactly one `margen_string_free`, also on every path.
- [ ] Every array has exactly one `_free`, and its items are not released separately.
- [ ] Every union result has its `_clear`.
- [ ] Nothing is released through a cast *and* through its own type.
- [ ] A handle stored for later has its own `_retain`.
- [ ] Where a release must not wait, it uses `_release_later`, and something calls `margen_drain_release_queue()`.
- [ ] The tests run clean under AddressSanitizer and Valgrind.

The pattern that makes this manageable is one cleanup label per function: declare everything at the top as `NULL`,
`goto done` on any failure, and release everything under `done:`. Releasing `NULL` and freeing a null string do
nothing, so the cleanup code does not need to know how far the function got.

## A complete example

This program makes a window, adds a list item, reads the list back and frees everything it was given, on every path.

```c
#include <stdio.h>
#include <margen/window.h>

/* Prints the text of every <li> in the document. */
static margen_status print_items(margen_document* document)
{
    margen_status status = MARGEN_OK;
    margen_node_list* items = NULL;

    status = margen_document_query_selector_all(document, margen_str_from_cstr("li"), &items);
    if (status != MARGEN_OK)
        goto done;

    uint32_t count = margen_node_list_length(items);
    for (uint32_t i = 0; i < count; i++) {
        margen_node* item = NULL;
        status = margen_node_list_item(items, i, &item);
        if (status != MARGEN_OK)
            goto done;
        margen_string text = margen_node_text_content(item);   /* owned: freed below */
        printf("- %s\n", text.data ? text.data : "");
        margen_string_free(text);
        margen_node_release(item);                              /* owned: released each time round */
    }

done:
    margen_node_list_release(items);
    return status;
}

/* Adds <li>text</li> to the first <ul>. */
static margen_status add_item(margen_document* document, const char* text)
{
    margen_status status = MARGEN_OK;
    margen_element* list = NULL;
    margen_element* item = NULL;
    margen_node* added = NULL;

    status = margen_document_query_selector(document, margen_str_from_cstr("ul"), &list);
    if (status != MARGEN_OK)
        goto done;
    if (list == NULL) {                                         /* no match is not an error */
        status = margen_set_last_error(MARGEN_NOT_FOUND_ERR, margen_str_from_cstr("the page has no <ul>"));
        goto done;
    }
    status = margen_document_create_element(document, margen_str_from_cstr("li"), NULL, &item);
    if (status != MARGEN_OK)
        goto done;
    status = margen_node_set_text_content(margen_element_as_node(item), margen_str_from_cstr(text));
    if (status != MARGEN_OK)
        goto done;
    /* appendChild returns the node it added: another reference, released below. */
    status = margen_node_append_child(margen_element_as_node(list), margen_element_as_node(item), &added);

done:
    margen_node_release(added);
    margen_element_release(item);
    margen_element_release(list);
    return status;
}

int main(void)
{
    margen_status status = MARGEN_OK;
    margen_window* window = NULL;
    margen_document* document = NULL;

    margen_window_init init;
    margen_window_init_default(&init);
    init.html = margen_str_from_cstr("<!doctype html><ul><li>Tea</li><li>Cake</li></ul>");

    status = margen_window_new(&init, &window);
    if (status != MARGEN_OK)
        goto done;
    document = margen_window_document(window);                  /* owned: released below */

    status = add_item(document, "Bread");
    if (status != MARGEN_OK)
        goto done;
    status = print_items(document);

done:
    if (status != MARGEN_OK) {
        margen_string message = margen_last_error_message();
        fprintf(stderr, "failed: %s (%s)\n", message.data ? message.data : "", margen_status_name(status));
        margen_string_free(message);
    }
    margen_document_release(document);
    margen_window_release(window);
    return status == MARGEN_OK ? 0 : 1;
}
```

Every `_release` and `margen_string_free` in it answers one rule above: the list and the items from
`query_selector_all` and `item` (rule 1), the text from `text_content` (rule 9), the node `appendChild` returns
(rule 1 again, easy to miss), and the window and document on the way out of `main`, on the error path too (rule 16).

## Finding leaks and double releases

Run your tests under a memory checker. Both of these report a leak with the place it was allocated, and a double
release or a use after release with the place it happened.

**AddressSanitizer**, built into GCC and Clang, is fast enough to leave on for every test run:

```sh
cc -std=c11 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer \
   my_program.c $(pkg-config --cflags --libs margen) -o my_program
ASAN_OPTIONS=detect_leaks=1:abort_on_error=1 ./my_program
```

A leak report names the Margen function that gave you the unreleased handle or string; follow it to the call in your
code and add the missing release. On macOS, leak detection needs the Clang from Homebrew or `leaks --atExit -- ./my_program`.

**Valgrind**, on Linux, needs no rebuild and is slower:

```sh
cc -std=c11 -g my_program.c $(pkg-config --cflags --libs margen) -o my_program
valgrind --leak-check=full --show-leak-kinds=definite,indirect --errors-for-leak-kinds=definite,indirect \
         --error-exitcode=1 ./my_program
```

"Definitely lost" and "indirectly lost" blocks are leaks in your program. "Still reachable" blocks at exit are memory
the engine keeps for the life of the process (caches and shared strings, as WebKit does); they are not leaks.

Margen's own tests run the bindings the same way: the test library counts live handles and strings and fails a test
that leaves any behind, and the engine's crates are tested under AddressSanitizer in CI.
