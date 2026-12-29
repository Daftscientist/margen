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

Some events come a moment after their cause, such as `toggle`, and so do the calls of a {{MutationObserver}}. {{Window.runTasks}} runs what waits.
