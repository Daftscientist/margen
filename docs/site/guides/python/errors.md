---
title: Handle errors
group: Tasks
order: 9
summary: Catch what goes wrong, by name.
short: Every failed call raises an exception. Each web error is a Python class of its own.
search: exception, raise, throw, catch, try, DOMException, error handling, message
---

{{program errors}}

## The classes

Every web error is a kind of `margen.DomException`. It has a `name`, a `code` and a message.

Two names would clash with Python's own, so they are `SyntaxError_` and `TimeoutError_`.

A wrong argument raises Python's `TypeError`, and a number out of range raises `ValueError`.

{{errors}}

## Errors in a listener

An exception in your listener does not stop the page. Python prints it, and the next listener runs.

## Bad HTML is not an error

HTML never fails to open. Margen repairs it, as browsers do.
