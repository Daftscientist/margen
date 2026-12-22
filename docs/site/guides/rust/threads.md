---
title: Threads and async
group: Tasks
order: 10
summary: What may cross to another thread.
short: Strings may cross to other threads. Windows and elements may not, and the compiler checks it.
---

{{program threads}}

## The compiler helps

No handle is `Send` or `Sync`. Move one into another thread and your program does not compile.

## A thread for pages

{{program engine-thread}}

When many threads need pages, give Margen a thread of its own and send it work.

## Async

No Margen call waits. In an async program, use a single-threaded runtime or the thread above.
