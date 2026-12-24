---
title: Threads and async
group: Tasks
order: 10
summary: Share a page between threads.
short: Any thread may use any window and any element. You need no lock.
---

{{program threads}}

## Share a page

Calls take turns inside Margen. Copying or destroying an element is safe on any thread too.

A listener runs on the thread that fires the event. Guard your own data if two threads can fire it.

## Many calls at once

{{program batch}}

Each call from your thread is handed over to Margen's, which takes a few microseconds. {{Window.batch}} hands over a whole function, so a long loop is much faster.

What your function returns or throws comes back out of `batch`.

## With an event loop

A small call is over in microseconds, so call it from the loop. Send slow work, such as opening a big page, to `std::async` or your thread pool.

## More cores

Threads do not make more pages at once. Start more processes for that.
