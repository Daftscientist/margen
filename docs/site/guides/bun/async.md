---
title: Promises and workers
group: Tasks
order: 10
summary: Use Margen next to promises and worker threads.
short: Margen calls never wait, so none of them returns a promise. Keep them all on one thread.
---

{{program promise}}

## Wait for an event

Wrap a listener in a promise, as above. Use `once: true` so that it goes away by itself.

## With workers

{{program worker}}

{{program worker-worker}}

The main thread owns the page. A worker takes plain data and sends plain data back. `margen` refuses to load in a second thread.

## Changes happen at once

There is nothing to flush and nothing to batch. The next line of your code already sees the change.
