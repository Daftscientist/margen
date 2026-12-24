---
title: Threads and asyncio
group: Tasks
order: 10
summary: Call Margen from threads and from asyncio.
short: Any thread may call Margen. In asyncio, every method also has a form you can `await`.
---

{{program threads}}

## With threads

Threads can share a window and its elements, and you need no lock. Other Python threads go on while a call waits.

## With asyncio

{{program asyncio-calls}}

Every method has an `_async` form. It runs on a thread of Margen's, and your event loop goes on.

`margen.run_async` does the same for a function of your own. Calls run one after another, in the order you started them.

A plain call is fine in asyncio too. It takes a few microseconds, but opening a big page takes longer.

## Many calls at once

{{program batch}}

Each call from your thread is handed over to Margen's. {{Window.batch}} hands over a whole function, so a long loop is much faster.

## Wait for an event

{{program asyncio-event}}

A listener runs on the thread that fires the event. If that is not the loop's thread, finish the `Future` with `loop.call_soon_threadsafe`.

## More cores

Threads do not make more pages at once. Use `multiprocessing` with the `spawn` start method.
