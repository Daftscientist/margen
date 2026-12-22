---
title: Threads
group: Tasks
order: 10
summary: Use Margen next to other threads.
short: Keep every Margen call on one thread. A worker may only give a reference back.
---

{{program threads}}

## One thread for pages

The first thread to open a window owns Margen. On any other thread, `margen_window_new` gives `MARGEN_INVALID_STATE_ERR`.

Ask `margen_is_document_thread()` when you are not sure where you are.

## The one exception

Every kind of object has a `_release_later` function. A worker may call it. The page thread does the work when it calls `margen_drain_release_queue`.
