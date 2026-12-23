---
title: Listen to events
group: Tasks
order: 7
summary: Run a closure when something happens in the page.
short: Wrap a closure in {{EventListener}} and add it. Fire events yourself with {{EventTarget.dispatchEvent}}.
search: onclick, click, callback, listener, MutationObserver
---

{{program listen}}

## Fire an event

Margen has no mouse. Your program says what happened by making an {{Event}} and calling {{EventTarget.dispatchEvent}}.

Your closure runs inside that call. Any thread may fire an event, so the closure must be `Send`: share data with `Arc`, not `Rc`.

## Say no

{{program cancel}}

{{EventTarget.dispatchEvent}} gives `false` when a listener refused the event.

## See what changed

A {{MutationObserver}} notes every change you ask it to watch. A window has no event loop yet, so your function is not called: ask with {{MutationObserver.takeRecords}}.
