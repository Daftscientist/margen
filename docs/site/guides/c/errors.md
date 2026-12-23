---
title: Handle errors
group: Tasks
order: 9
summary: Read the status of a call, and the message behind it.
short: A call that can fail gives a `margen_status`. Zero, or `MARGEN_OK`, means that it worked.
search: exception, raise, throw, catch, try, DOMException, error handling, message
---

{{program errors}}

## What went wrong

`margen_last_error_name` and `margen_last_error_message` describe the last failure on this thread. Free both strings.

## After a failure

The result is left as it was, and nothing needs freeing.

## Calls that cannot fail

Some functions give their value directly, such as {{Element.tagName}}. They do not check for `NULL`, so pass a real object.

## Bad HTML is not an error

HTML never fails to open. Margen repairs it, as browsers do.
