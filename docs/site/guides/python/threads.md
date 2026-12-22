---
title: Threads and asyncio
group: Tasks
order: 10
summary: Use Margen next to threads and asyncio.
short: Keep every Margen call on one thread. An asyncio loop on that thread is fine.
---

{{program asyncio-read}}

## With asyncio

Wait for slow things with `await`, then work on the page. No Margen call waits, so none of them needs `await`.

## Wait for an event

{{program asyncio-event}}

A listener can finish a `Future`. Your code waits for it like for anything else.

## With threads

{{program threads}}

The first thread to open a window owns Margen. Give other threads strings, never elements.
