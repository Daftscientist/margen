---
title: Handle errors
group: Tasks
order: 9
summary: Catch what goes wrong, by name.
short: Every failed call throws. The error has the name a browser would give it.
search: exception, raise, throw, catch, try, DOMException, error handling, message
---

{{program errors}}

## The classes

Every web error is a `DomException`, with a `name`, a `code` and a message. The common ones are classes too, such as `InvalidCharacterError`.

A wrong argument throws a `TypeError`.

{{errors}}

## Errors in a listener

{{program listener-error}}

An error in your listener does not stop the page. It goes to the function you give `setCallbackErrorHandler`, or to `console.error`.

## Bad HTML is not an error

HTML never fails to open. Margen repairs it, as browsers do.
