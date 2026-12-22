---
title: Threads
order: 4
summary: Any thread may call Margen. Calls take turns.
short: Call Margen from any thread. Calls take turns, so you need no lock.
---

{{diagram threads}}

## Margen has its own thread

A thread is one line of work in your program. Margen does all its work on one of its own. Your call is handed to it, and your thread waits for the answer.

## Calls take turns

Two threads can use one page. Each call ends before the next one starts, so nobody sees half a change.

Another thread's call may still come between two of yours. In most languages a **batch** runs many calls as one, which is also faster.

## Listeners

A listener runs on the thread that fired the event. When that call returns, every listener has finished.

Never let a listener wait for another thread that is calling Margen. Each would wait for the other, forever.

## More than one page at once

All windows share Margen's one thread, so more threads do not make more pages at once. To use more cores, start more processes.

{{in-your-language threads async}}
