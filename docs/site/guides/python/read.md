---
title: Read a page
group: Tasks
order: 1
summary: Take names, attributes and classes out of HTML.
short: Open the page in a window. Walk to an element and ask it for what you need.
---

{{program read}}

## Get to an element

{{Node.firstChild}} takes one step down the page. It gives you a **node**: an element, a piece of text or a comment.

Only an element has attributes and classes. `Element.downcast(node)` gives you the element, or `None` when the node is something else.

## Not yet

- You cannot reach anything inside the `<body>` of an HTML page. The first step from `<html>` leads to its `<head>`, and there is no step sideways.
- You cannot read or write text.
- You cannot find elements with CSS selectors.

Until then, open well-formed markup [as XML](#xml-too): there the first step leads to your own element. {{status}} shows what each language can do.

## Read it

- {{Element.tagName}} is its name, in capitals.
- {{Element.getAttribute}} gives an attribute, or `None` when it is not there.
- {{Element.classList}} holds its classes.

## From a file

{{program read-file}}

Margen takes text. Any way to get a string will do.

## XML too

{{program cook-path}}

Say `content_type="application/xml"`. Names then keep their case, and every attribute needs quotes: `class="fruit"`.
