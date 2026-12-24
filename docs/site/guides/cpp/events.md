---
title: Listen to events
group: Tasks
order: 7
summary: Run a lambda when something happens in the page.
short: Make a listener from a lambda and add it. Fire events yourself with {{EventTarget.dispatchEvent}}.
search: onclick, click, callback, listener, MutationObserver
---

{{program listen}}

## Fire an event

Margen has no mouse. Your program says what happened by making an {{Event}} and calling {{EventTarget.dispatchEvent}}.

Your lambda runs inside that call. When it returns, every listener has finished.

## Mind what you capture

A listener lives as long as its element. What you capture by reference must live as long too.

## See what changed

A {{MutationObserver}} notes every change you ask it to watch. A window has no event loop yet, so your function is not called: ask with {{MutationObserver.takeRecords}}.
