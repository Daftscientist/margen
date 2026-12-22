---
title: Threads
order: 4
summary: One thread talks to Margen. Other threads send it work.
short: The thread that opens the first window is the only one that may use Margen. Other threads hand it text and get text back.
---

{{diagram threads}}

## One thread for pages

A thread is one line of work in your program. The first thread that opens a window becomes the page thread, until the program ends.

Any other thread that tries to open a window gets an error.

## Sharing work

Do slow things, such as downloads, on other threads. Send the page thread plain text. Let it send plain text back.

Never pass an element to another thread. Pass what you read from it.

## Listeners

Your listeners run on the page thread, inside the call that fires the event. When that call returns, they have all finished.

## More than one page at once

One program works on one page at a time. To use more cores, start more programs, each with its own page thread.

{{in-your-language threads}}
