---
title: Type hints
group: Python and Margen
order: 2
summary: Let your editor and type checker help you.
short: Every class and function has type hints. Editors show them, and type checkers read them.
---

{{program hints}}

## In your editor

Hover over a call to see what it takes and gives back. No plugin or extra package is needed.

## The None you must check

Some calls give an element or `None`. A type checker tells you when you forgot to look. {{Document.querySelector}} is the one you meet first.

## Ask for one kind of element

{{Document.querySelector}} promises an `Element`. Check with `isinstance`, as above, and the checker knows that a link has an {{HTMLAnchorElement.href}}.
