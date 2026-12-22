---
title: Speed
order: 8
summary: What a call costs, and how to keep big loops fast: fewer crossings, bulk results, batched work.
---

Every call into Margen crosses from your language into native code and back, and, from your program's threads, over to
the engine's thread and back. In Rust, C and C++ the crossing into native code is a plain function call. In Python and
Bun it costs more: tens of nanoseconds per call as designed, more today with the `ctypes` and `bun:ffi` packages. The
hand-over to the engine's thread costs a few microseconds in every language (see
[Batch many small calls](#batch-many-small-calls)). A call that does real work (a layout, a selector match over a big page) costs what the work costs,
whatever the language. So for speed, the question is how many crossings your loop makes.

## Targets

What a call should cost on the engine's thread, as inside a batch:

| Language | A call costs | Because |
|---|---|---|
| Rust, C, C++ | a direct call | same process, no conversion; the C++ layer is inline over the C API |
| Python | 30 to 40 ns (design target) | a generated CPython extension, the fast calling convention, attributes as type slots |
| Bun | 10 to 20 ns (design target) | `bun:ffi` compiles each binding to a direct call; handles and numbers pass as plain values |

Python's current `ctypes` binding is slower than its target (about a microsecond per call inside a batch), and every
call in Bun is handed over; the targets are what the released packages are built to meet. The measurements are in the
[bindings README](https://github.com/Daftscientist/margen/blob/main/bindings/README.md#on-and-off-the-document-thread).

## Ask once for many results

A call that returns many things crosses once, however many there are. Use it instead of a loop of small calls.

- **Geometry of many elements:** `boxes(window)` returns every box in one native block. Calling
  `getBoundingClientRect` on 10,000 elements is 10,000 crossings and 10,000 rectangle objects; `boxes` is one.
- **Finding many elements:** `querySelectorAll` with one selector is one call; walking the tree with `firstChild`
  and `nextSibling` is two per node.
- **Text:** `textContent` of a container gives all its text at once.
- **Markup:** setting `innerHTML` on a container parses everything in one call; appending nodes one by one is
  several calls per node.

```example
items = document.querySelectorAll("li")
count = items.length
list = document.querySelector("ul")
list.innerHTML = "<li>One</li><li>Two</li><li>Three</li>"
```

Bulk data (box trees, display lists, pixels) stays native until you read it, and in Python and Bun it is exposed as a
buffer (the buffer protocol, an `ArrayBuffer`) that numpy or typed arrays read without copying.

## Let the engine do the work in one go

Style and layout are lazy: the window restyles and lays out only when something needs the result, and only what
changed. That makes the order of your calls matter.

- **Write, then read.** Changing a class and then reading a size makes the window lay out to answer the read.
  Changing a hundred classes and then reading a hundred sizes lays out once; alternating writes and reads lays out a
  hundred times.
- **Change many nodes off the tree.** Build new content in a `DocumentFragment` or a detached element, then insert it
  once.
- **Prefer classes to inline styles** when changing many elements the same way: one class rule restyles them all.

## Batch many small calls

A call from one of your program's threads is handed to the engine's thread and waited for. That hand-over costs a few
microseconds, far more than most calls do by themselves. It hardly shows for a handful of calls and dominates a loop of
thousands.

::: rust cpp python
Wrap the loop in `window.batch(fn)`, so the whole loop crosses in one hop.
:::

::: c
Put the loop in a function and run it with `margen_run_on_document_thread`, so the whole loop crosses in one hop.
:::

::: bun
Bun has no batch, so prefer one call that does a lot, such as setting `innerHTML`, to many that each do a little.
:::

See [Threads](threads.md).

## Same object, no new wrapper

Each native node keeps its wrapper, so asking for the same node twice gives the same object (`is` in Python, `===`
in Bun) and allocates nothing the second time. Holding on to an element you use often is cheap; there is no need to
look it up again, and no need to cache its attributes yourself either, since reading one is a single crossing.

::: c
## In C

C has no wrapper layer to pay for, but every string you are given is an allocation you free. In a hot loop, prefer members
that give numbers, booleans or handles (`length`, `childElementCount`, `item`) to ones that give strings, and let the
engine compare (`classList.contains`, `matches`, `hasAttribute`) instead of reading a string out to compare it
yourself.
:::
