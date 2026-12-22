---
title: Threads
order: 7
summary: Which thread runs the page, using a window from other threads, and windows on many threads.
---

The DOM is single-threaded, in Margen as in a browser. Each window belongs to the thread that created it, the
**window's thread**: the engine runs every call there, and every callback (event listeners, mutation observers,
animation frames, the `Load` hook) runs there, synchronously, from inside the call that caused it.

What that means for your code depends on the language.

::: python bun rust
## Calling from another thread

Any thread may use any window and any object from it. A call made on the window's thread goes straight into the
engine. A call made on another thread is handed to the window's thread, runs there, and returns its result to the
caller, who waits. You never see a half-changed document, and nothing needs a lock.

A hand-over costs far more than the call itself, so a loop of small calls from another thread is slow. Put the loop in
a function and pass it to `window.batch`: the whole function runs on the window's thread in one hop.

```python
import threading

def fill():
    body = window.document.body
    for n in range(1000):
        item = window.document.create_element("p")
        item.text_content = f"Row {n}"
        body.append_child(item)

worker = threading.Thread(target=lambda: window.batch(fill))
worker.start()
worker.join()
```

```ts
// Bun runs your program on one thread, the window's, so batch simply calls the function.
window.batch(() => {
  for (let n = 0; n < 1000; n++) {
    const item = window.document.createElement("p");
    item.textContent = `Row ${n}`;
    window.document.body?.appendChild(item);
  }
});
```

```rust
use margen::{DomException, Window};

fn fill_from_worker(window: Window) -> std::thread::JoinHandle<Result<(), DomException>> {
    // Handles are Send + Sync: move one to another thread and call it there.
    std::thread::spawn(move || {
        window.batch(|| {
            // Many calls, one hop to the window's thread.
        })
    })
}
```
:::

::: python
Margen releases the GIL only for heavy calls (loading, layout, rendering), never for small ones such as getters, so
other Python threads keep running while a page lays out. The free-threaded build of Python 3.13 is supported.
:::

::: rust
Every handle is `Send + Sync`. Dropping a handle on another thread is safe too: the release is queued for the window's
thread.
:::

::: c cpp
## The window's thread

In C and C++ there is no hand-over: **call every function on the window's thread**, the thread that created the
window. Debug builds of the engine check it and stop with a message if you get it wrong; release builds do not check,
and a call from the wrong thread can corrupt the document.

The one exception is releasing. `margen_<interface>_release_later(handle)` may be called from any thread: it queues the
release, and the window's thread performs it the next time it runs its pending work. Use it when a handle's last owner
is on another thread.

To use the DOM from many threads, give each window one thread and send work to it, with a queue or your own task
system: the engine does not lock, so the queue is where threads meet.

`batch(fn)` exists in C and C++ for the same code shape as the other languages, and simply calls the function.
:::

::: c
```c
#include <margen/dom.h>

/* Called on any thread, for example by a worker that finished with a node. */
static void done_with(margen_node* node)
{
    margen_node_release_later(node);
}
```
:::

::: cpp
```cpp
#include <margen/margen.hpp>

// Every call runs on the thread that made the window; other threads send it work.
void render_on_this_thread()
{
    margen::WindowInit init;
    init.html = "<p>Hi</p>";
    margen::Window window(init);
    auto title = window.document().title();
}
```
:::

## Many windows

Windows do not share documents, so separate windows on separate threads run in parallel. A server that renders many
pages at once runs a pool of threads, each with its own windows.

## Callbacks

A callback runs on the window's thread, during the call that caused it: `dispatchEvent` runs listeners before it
returns, `advance` runs animation frames, `loaded` and the window's pending work deliver mutation records and `Load`
responses. A callback may call back into the engine (that is what a page script does), including calls that run
further callbacks.

Do not block a callback waiting for another thread that is itself waiting on the window: the window's thread is busy
running your callback, so neither can go on.
