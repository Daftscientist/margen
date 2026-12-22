---
title: Threads
order: 7
summary: Using a window from any thread, where callbacks run, and making many calls in one hop.
---

The DOM is single-threaded, in Margen as in a browser. Margen runs the engine on a thread of its own, the **window's
thread** (the C headers and the design call it the *document thread*), which starts when the library is first used. All
windows share it.

**Any thread may use any window and any object from it.** A call from one of your threads is handed to the window's
thread, runs there, and returns its result to the caller, who waits. You never see a half-changed document, and nothing
needs a lock.

Calls from different threads run one at a time, in the order they arrive. A *sequence* of calls is not atomic: another
thread's call may come between two of yours.

::: python bun rust
## Calling from another thread
:::

::: rust
Every handle is `Send` and `Sync`, so move it, share it or borrow it from another thread as you would any other value.
Dropping a handle is a call like any other, safe on every thread.

```rust
use margen::{DomException, Window};

fn use_from_worker(window: Window) -> std::thread::JoinHandle<Result<(), DomException>> {
    // Move the window to another thread and call it there.
    std::thread::spawn(move || {
        let document = window.document();
        let _title = document.query_selector("h1")?;
        Ok(())
    })
}
```
:::

::: python
Threads and `concurrent.futures` workers use the same objects directly. The interpreter lock is released while a call
waits, so other Python threads keep running while the engine works. The free-threaded build of Python 3.13 is supported.

```python
import threading

def add_row():
    row = window.document.create_element("p")
    window.document.body.append_child(row)

worker = threading.Thread(target=add_row)
worker.start()
worker.join()
```

For asyncio, every operation also has an `_async` form (`await element.append_child_async(child)`), and
`await margen.run_async(f)` runs a function of several calls. They run on one worker thread, in the order you started
them, so the event loop keeps running while the engine works.
:::

::: bun
Every JavaScript thread may use the library, the main one and each `Worker`. JavaScript objects stay in the thread that
made them, so a worker makes its own window.

Every operation also has an `Async` form that returns a promise, and `runAsync(fn)` runs a function of several calls.
The call runs in a later turn of the event loop, in the order you started them, and still blocks the thread while the
engine works: it gives the event loop turns, not parallelism.
:::

::: c cpp
## Releasing from any thread

A release is a call like any other: a handle may be released, or a C++ object destroyed, on any thread, and the call
waits for the engine. Where a release must not wait, such as in a finaliser,
`margen_<interface>_release_later(handle)` queues it without waiting, and `margen_drain_release_queue()` runs the queue.
:::

::: c
```c
#include <margen/dom.h>

/* A finaliser must not block, so it queues the release. */
static void done_with(margen_node* node)
{
    margen_node_release_later(node);
}
```
:::

::: python rust c cpp
## Many calls in one hop

A hand-over costs a few microseconds, far more than most calls do by themselves, so a loop of many small calls is slow.
Run the loop on the window's thread instead: the whole loop then costs one hand-over, and every call in it is direct.
The function runs on the window's thread, not on yours, so your thread's thread-local values are not visible inside it.
:::

::: python
```python
def fill(document):
    for n in range(1000):
        item = document.create_element("p")
        item.text_content = f"Row {n}"
        document.body.append_child(item)

window.batch(fill)
```

From an `async` function, use `await window.batch_async(fill)`.
:::

::: rust
```rust
use margen::{DomException, Window};

fn fill(window: &Window) -> Result<(), DomException> {
    window.batch(|document| {
        // Many calls, one hop to the window's thread.
        let _body = document.body();
    })
}
```
:::

::: cpp
```cpp
#include <margen/margen.hpp>

void fill(margen::Window& window)
{
    window.batch([&] {
        // Many calls, one hop to the window's thread.
        auto document = window.document();
    });
}
```
:::

::: c
`window.batch` of the other languages is `margen_run_on_document_thread` in C:

```c
#include <margen/dom.h>

/* Runs on the window's thread: every call in it is direct. */
static void set_hidden(void* context)
{
    margen_element* element = context;
    margen_element_set_attribute(element, margen_str_from_cstr("hidden"), margen_str_from_cstr(""));
}

static bool hide(margen_element* element)
{
    return margen_run_on_document_thread(set_hidden, element);
}
```
:::

::: c cpp
## A program with one thread

A program that uses Margen from one thread only can make that thread the window's thread, by calling
`margen_init_document_thread()` before anything else. Its calls are then direct, with no hand-over. Calls from other
threads fail with `InvalidStateError`, because there is no thread to hand them to, and a release on another thread does
nothing, so queue it with `_release_later`.
:::

## Callbacks

A callback (an event listener, a mutation observer, the `Load` hook) runs on the thread whose call caused it, while
that call waits: `dispatchEvent` runs listeners on the thread that called it, before it returns. So a listener added on
one thread runs on whichever thread dispatches the event, and what it shares with the rest of your program must be safe
to use from there. A callback may call back into the library, including calls that run further callbacks.

Do not make a callback wait for another thread that is using the library, or for a lock such a thread holds: the
engine is busy with the call that started the callback, so neither can go on. That includes waiting inside a callback
for the result of an asynchronous call.

## Many windows

Windows do not share documents, but they do share the one thread, so calls on different windows take turns too: using
more threads does not render more pages at once. To use several cores, run several processes. A process that `fork`s
after using the library must `exec` in the child before the child uses it (in Python, start workers with
`multiprocessing`'s `spawn`).
