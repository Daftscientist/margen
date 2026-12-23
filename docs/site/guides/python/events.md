---
title: Listen to events
group: Tasks
order: 7
summary: Run your function when something happens in the page.
short: Wrap your function in {{EventListener}} and add it to an element. Fire events yourself with {{EventTarget.dispatchEvent}}.
search: onclick, click, callback, listener
---

{{program listen}}

## Fire an event

Margen has no mouse. Your program says what happened by making an {{Event}} and calling {{EventTarget.dispatchEvent}}.

Your function runs inside that call. When it returns, every listener has finished.

A method works too: `EventListener(self.on_click)`.

## Let an event rise

{{program bubble}}

With {{Event.constructor as bubbles=True}} the event also reaches the elements around it. {{Event.currentTarget}} is the element that is listening.

## Listen once

{{program once}}

## Not yet

- You cannot remove a listener.
- You cannot cancel or stop an event.
- There is no `click()`. Fire the event yourself.
