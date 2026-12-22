---
title: Threads and async
group: Tasks
order: 10
summary: Use Margen next to other threads.
short: Keep every Margen call on one thread. Give the others strings.
---

{{program threads}}

## One thread for pages

The first thread to open a window owns Margen. On any other thread, opening a window throws an `InvalidStateError`.

## Copying counts too

Copying or destroying an element is also a call to Margen. Never let a worker hold one, not even by value.

## With an event loop

No Margen call waits. Post your work to the thread of the loop, as you do for a user interface.
