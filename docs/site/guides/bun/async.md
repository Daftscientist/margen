---
title: Promises and workers
group: Tasks
order: 10
summary: Use Margen with promises and in workers.
short: Every method also has a form that returns a promise. A worker can use Margen too, with a window of its own.
---

{{program async}}

## With await

Every method has an `Async` form. It runs in a later turn of the event loop, so timers and other promises get their turn first.

`runAsync` does the same for a function with several calls. The work itself still happens on your thread's time.

A plain call takes a few microseconds, so you rarely need these.

## Wait for an event

{{program promise}}

Wrap a listener in a promise. Use `once: true` so that it goes away by itself.

## In a worker

{{program worker}}

{{program worker-worker}}

A worker loads `margen` and opens its own window. Elements stay in the thread that made them, so send plain data between threads.

Workers keep your main thread free. They share one engine, so they do not make more pages at once.
