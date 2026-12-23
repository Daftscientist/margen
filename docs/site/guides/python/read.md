---
title: Read a page
group: Tasks
order: 1
summary: Take names, attributes and classes out of HTML.
short: Open the page in a window. Walk to an element and ask it for what you need.
search: get, element, body, text, selector, find, beautifulsoup, parse, downcast
---

{{program read}}

## Get to an element

{{Node.firstChild}} takes one step down the page. It gives you a **node**: an element, a piece of text or a comment.

Only an element has attributes and classes. {{Element.downcast as Element.downcast(node)}} gives you the element, or `None` when the node is something else.

## Not yet

- You cannot step sideways, only down to the first child. In a list you reach the first item and not the second.
- So you cannot reach anything inside the `<body>` of an HTML page. The first step from `<html>` leads to its `<head>`.
- You cannot read or write text.
- You cannot find elements with CSS selectors.

Until then, open your markup [as XML](#xml-too): there the first step leads to your own element. {{status}} shows what each language can do.

## Read it

- {{Element.tagName}} is its name, in capitals. In XML it is as you wrote it.
- {{Element.getAttribute}} gives an attribute, or `None` when it is not there. Test with `is None`: an empty attribute is `""`, which is false too.
- {{Element.classList}} holds its classes.

## From a file

{{program read-file}}

Margen takes text. Any way to get a string will do.

## XML too

{{program cook-path as read-xml.py}}

Say `content_type="application/xml"`. Names then keep the case you wrote.

XML is strict. Close every element, put them all inside one, and quote every attribute: `class="fruit"`.
