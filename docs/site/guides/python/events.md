---
title: Listen to events
group: Tasks
order: 7
summary: Run your function when something happens in the page.
short: Wrap your function in `EventListener` and add it to an element. Fire events yourself with `dispatch_event`.
---

{{program listen}}

## Fire an event

Margen has no mouse. Your program says what happened by making an {{Event}} and calling {{EventTarget.dispatchEvent}}.

Your function runs inside that call. When it returns, every listener has finished.

A method works too: `EventListener(self.on_click)`.

## Let an event rise

{{program bubble}}

With `bubbles=True` the event also reaches the elements around it. `current_target` is the element that is listening.

## Listen once

{{program once}}
