---
title: Change a page
group: Tasks
order: 2
summary: Make elements, set attributes and put things in the page.
short: Make an element from the document, give it attributes, and append it to another one.
search: add, remove, set, class, attribute, element
---

{{program build}}

## Make and add

{{Document.createElement}} makes an element that is in no page yet. {{Node.appendChild}} puts it inside another one, at the end.

An element has one place. Append it again and it moves.

## Add to a list

{{program add-item}}

This list is opened [as XML](read.md), because you cannot reach the `<body>` of an HTML page yet. You cannot set text yet either.

Keep what {{Node.appendChild}} gives you. You cannot get to a later item from the list.

## Attributes

{{program attributes}}

An attribute without a value, such as `disabled`, is an empty string. Python's `True` is not a string, so write `""`.

## Classes

{{DOMTokenList.add}} takes as many names as you like. A class that is already there is not added twice.
