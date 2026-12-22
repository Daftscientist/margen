---
title: Threads and async
group: Tasks
order: 10
summary: Share a page between threads.
short: Windows and elements are `Send` and `Sync`. Move them, share them, or borrow them from another thread.
---

{{program threads}}

## Share a page

Calls take turns inside Margen, so you need no `Mutex` around a page. Dropping an element is safe on any thread too.

A listener runs on the thread that fires the event, so its closure must be `Send`. Use `Arc` where you would use `Rc`.

## Many calls at once

{{program batch}}

Each call from your thread is handed over to Margen's, which takes a few microseconds. {{Window.batch}} hands over a whole closure, so a long loop is much faster.

The first `?` is for the batch, and the second is for what your closure returns.

## Async

You can hold an element across an `.await`. A call blocks for a few microseconds, which an async runtime does not mind.

Opening a big page or reading many styles takes longer. Do that in `spawn_blocking`, or your runtime's name for it.

## More cores

Threads do not make more pages at once. Start more processes for that.
