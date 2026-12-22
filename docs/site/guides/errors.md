---
title: Errors
order: 6
summary: How a failing call tells you what went wrong, in each language, and which errors to expect.
---

A call fails where it would throw on the web, with the web's error: a `DOMException` with a name such as
`SyntaxError` or `NotFoundError`, or a plain `TypeError` or `RangeError`. Each reference page lists, member by member,
which errors a call can raise and when. Your language receives them in its own way.

::: python
## In Python

Errors are exceptions. Each `DOMException` name is a subclass of `margen.DOMException`, so you can catch one kind or
all of them. Two are renamed so they do not hide Python's own: the DOM's `SyntaxError` is `margen.DOMSyntaxError`
and its `TimeoutError` is `margen.DOMTimeoutError`. WebIDL's `TypeError` is Python's `TypeError`, and `RangeError` is
`ValueError`.

```python
from margen import DOMException, DOMSyntaxError, Window

window = Window(html="<p>Hi</p>")
try:
    window.document.query_selector("p[")
except DOMSyntaxError as error:
    print("not a selector:", error)
except DOMException as error:
    print(error.name, error)
```
:::

::: bun
## In Bun

Errors are thrown, exactly as in a browser: a `DOMException` whose `name` says which error it is, or a `TypeError` or
`RangeError`. Code written for the web's DOM handles them the same way here.

```ts
import { Window } from "margen";

const window = new Window({ html: "<p>Hi</p>" });
try {
  window.document.querySelector("p[");
} catch (error) {
  if (error instanceof DOMException && error.name === "SyntaxError") console.log("not a selector:", error.message);
  else throw error;
}
```
:::

::: rust
## In Rust

Every call that can fail returns `Result<T, DomException>`. A `DomException` has the web's `name`, the legacy numeric
`code` and a `message`, and implements `std::error::Error`, so `?` works in functions that return a boxed error too.
Calls that cannot fail return their value directly; the reference shows each signature.

```rust
use margen::{DomException, Window};

fn find(window: &Window) -> Result<(), DomException> {
    match window.document().query_selector("p[") {
        Ok(found) => println!("found: {}", found.is_some()),
        Err(error) if error.name == "SyntaxError" => println!("not a selector: {}", error.message),
        Err(error) => return Err(error),
    }
    Ok(())
}
```
:::

::: cpp
## In C++

Errors are exceptions of type `margen::DomException`, a `std::runtime_error` whose `name()` is the web's name and
whose `what()` is the message. Calls that cannot fail are marked so in the reference and never throw.

```cpp
#include <iostream>
#include <margen/margen.hpp>

void find(margen::Window& window)
{
    try {
        window.document().query_selector("p[");
    } catch (const margen::DomException& error) {
        if (error.name() == "SyntaxError")
            std::cout << "not a selector: " << error.what() << "\n";
        else
            throw;
    }
}
```
:::

::: c
## In C

Every function that can fail returns a `margen_status`: `MARGEN_OK` (0), or a code for the error, such as
`MARGEN_SYNTAX_ERR` or `MARGEN_NOT_FOUND_ERR` (the numbers `DOMException.code` has in a browser), `MARGEN_TYPE_ERROR`
or `MARGEN_RANGE_ERROR`. Results come back through an out-parameter, which is only written on success. **Check every
status**: nothing stops your program if you do not, and the out-parameter is left as you set it.

After a failure, `margen_last_error_name()` and `margen_last_error_message()` describe it, as owned strings you free
with `margen_string_free`. The last error is kept per thread until the next failure; a successful call does not clear
it, so read it right after the call that failed.

```c
#include <stdio.h>
#include <margen/dom.h>

static margen_status find(margen_document* document)
{
    margen_element* found = NULL;
    margen_status status = margen_document_query_selector(document, margen_str_from_cstr("p["), &found);
    if (status == MARGEN_SYNTAX_ERR) {
        margen_string message = margen_last_error_message();
        printf("not a selector: %s\n", message.data ? message.data : "");
        margen_string_free(message);
        return status;
    }
    if (status != MARGEN_OK)
        return status;
    /* found may be NULL: no match is not an error. */
    margen_element_release(found);
    return MARGEN_OK;
}
```

`margen_status_name(status)` gives the name for a code (`"SyntaxError"`), as a static string you must not free. The
[C memory guide](c-memory.md) shows how to release everything on every path out of a function.
:::

## The errors you will meet most

| Error | When |
|---|---|
| `SyntaxError` | A selector, a CSS value or a URL that does not parse. |
| `NotSupportedError` | A member whose engine is not in the window's engines (the message names the engine and its package), or a feature this build does not have. |
| `HierarchyRequestError` | A tree change that would make an invalid tree: a node inside itself, a second root element, text directly in a document. |
| `NotFoundError` | A node that should be a child of this one is not (`removeChild`, `insertBefore`). |
| `InvalidCharacterError` | A name that is not a valid element or attribute name. |
| `InvalidStateError` | An object in the wrong state for the call: an event already being dispatched, a popover not in the document. |
| `WrongDocumentError` | An element passed to an output function that is not in a window's document. |
| `TypeError` | An argument of the wrong kind, or a required one missing. |
| `RangeError` | A number out of range, such as a negative scale. |

Not finding something is not an error: `querySelector`, `getElementById`, `closest` and the like return null (`None`,
`Option::None`, `std::nullopt`, `NULL`) when nothing matches.

## Errors inside your callbacks

An exception or panic inside a callback you gave Margen (an event listener, a `Load` hook, an animation frame) never
reaches the engine. It is reported (to `sys.unraisablehook` in Python, `reportError` in Bun, the log in Rust and C++),
and the engine carries on, as a browser does when a listener throws. A C callback has no way to fail: it returns
nothing, or writes its answer to `out`.
