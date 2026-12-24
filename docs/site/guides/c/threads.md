---
title: Threads
group: Tasks
order: 10
summary: Share a page between threads.
short: Any thread may call any function with any object. You need no lock.
---

{{program threads}}

## Share a page

Calls take turns inside Margen. Give each thread a reference of its own, and let that thread release it.

The last error belongs to the thread that made the call. Read it on that thread.

## Many calls at once

{{program batch}}

Each call from your thread is handed over to Margen's, which takes a few microseconds. {{Window.batch}} hands over a whole function, so a long loop is much faster.

It gives `false` if the function could not run.

## Only one thread

If your program calls Margen from one thread only, call `margen_init_document_thread` there, before anything else. Every call is then direct.

After that, calls from other threads fail with `MARGEN_INVALID_STATE_ERR`.

## More cores

Threads do not make more pages at once. Start more processes for that.
