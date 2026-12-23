---
title: Listen to events
group: Tasks
order: 7
summary: Run your function when something happens in the page.
short: Add any function as a listener. Fire events yourself with {{EventTarget.dispatchEvent}}.
search: onclick, click, callback, listener
---

{{program listen}}

## Fire an event

Margen has no mouse. Your program says what happened by making an {{Event}} and calling {{EventTarget.dispatchEvent}}.

Your function runs inside that call, not in a later turn of the event loop. Margen does not wait for the promise of an `async` listener.

## Let an event rise

{{program bubble}}

With {{Event.constructor as bubbles: true}} the event also reaches the elements around it. {{Event.currentTarget}} is the element that is listening.

## Listen once

{{program once}}

## Not yet

- You cannot remove a listener.
- You cannot cancel or stop an event.
- There is no `click()`. Fire the event yourself.
