---
title: Handle errors
group: Tasks
order: 9
summary: Results, options and what they mean.
short: A call that can fail gives a `Result`. A call that may find nothing gives an `Option`.
search: exception, throw, catch, try, Result, unwrap, DOMException, error handling, message
---

{{program errors}}

## The error

`DomException` has a `name`, a `code` and a `message`, like the error a browser throws. It works with `?` and with `Box<dyn Error>`.

{{errors}}

## Calls that cannot fail

Some calls give their value directly, such as {{Element.tagName}}. The signature always tells you.

## Bad HTML is not an error

HTML never fails to open. Margen repairs it, as browsers do.
