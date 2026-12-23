---
title: Listen to events
group: Tasks
order: 7
summary: Call a function when something happens in the page.
short: Make a listener from a function and a pointer of yours. Fire events yourself.
search: onclick, click, callback, listener, MutationObserver, user_data
---

{{program listen}}

## Your pointer

The second argument of {{EventListener.constructor}} comes back in every call. Use it to reach your own data.

The third argument is a function that frees that data when the listener goes away. Pass `NULL` when there is nothing to free.

## Fire an event

Margen has no mouse. Your program makes an event and dispatches it. Your function runs inside that call.

## See what changed

A {{MutationObserver}} notes every change you ask it to watch. A window has no event loop yet, so your function is not called: ask with {{MutationObserver.takeRecords}}.
