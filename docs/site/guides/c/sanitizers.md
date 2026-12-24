---
title: Find mistakes with sanitizers
group: C and Margen
order: 2
summary: Let the compiler find leaks and wild pointers.
short: Build with AddressSanitizer while you work. It reports objects you forgot and objects you used too long.
---

```sh
clang -g -fsanitize=address,undefined ownership.c \
  $(pkg-config --cflags --libs margen) -o ownership
```

These docs build the [ownership program](ownership.md) that way, and it ends without a report.

## Read a leak report

The report names a function of `libmargen.so` and no line of yours. Look for an object without its `_release`, or a string that was not freed.

## Style sheets

The style engine keeps some memory until the program ends, to be faster. A report may list it. Test your clean-up with a page that has no CSS.
