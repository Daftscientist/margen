---
title: Listen to events
group: Tasks
order: 7
summary: Run your function when something happens in the page.
short: Add any function as a listener. Fire events yourself with {{HTMLElement.click}} or {{EventTarget.dispatchEvent}}.
search: onclick, click, callback, listener, EventListener, MutationObserver
---

{{program listen}}

## Fire an event

Margen has no mouse. Your program says what happened, with {{HTMLElement.click}} or by making an {{Event}} and calling {{EventTarget.dispatchEvent}}.

Your function runs inside that call, not in a later turn of the event loop. Margen does not wait for the promise of an `async` listener.

## Let an event rise

{{program bubble}}

With {{Event.constructor as bubbles: true}} the event also reaches the elements around it. {{Event.currentTarget}} is the element that is listening.

## Say no

{{program cancel}}

{{EventTarget.dispatchEvent}} gives `false` when a listener refused the event.

## Listen once

{{program once}}

{{EventTarget.removeEventListener}} takes a listener away. Give it the same function.

## See what changed

{{program watch}}

A window has no event loop yet, so the function you give a {{MutationObserver}} is not called. Ask with {{MutationObserver.takeRecords}}.
