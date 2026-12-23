---
title: Handle errors
group: Tasks
order: 9
summary: Exceptions, and what an empty optional means.
short: A failed call throws `margen::DomException`. A search that finds nothing gives an empty optional.
search: exception, raise, throw, catch, try, DOMException, error handling, message
---

{{program errors}}

## The exception

It is a `std::exception` with a `name()` and a `code()`, like the error a browser throws.

{{errors}}

## Errors in a listener

{{program listener-error}}

An exception must not pass through the engine. It goes to the handler you set, and the next listener runs.

## Bad HTML is not an error

HTML never fails to open. Margen repairs it, as browsers do.
