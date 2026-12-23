---
title: Read a page
group: Tasks
order: 1
summary: Take names, attributes and classes out of HTML.
short: Open the page in a window. Walk to an element and ask it for what you need.
search: get, element, body, text, selector, find, parse, downcast
---

{{program read}}

## Get to an element

{{Node.firstChild}} takes one step down the page. It gives you a **node**: an element, a piece of text or a comment.

Only an element has attributes and classes. {{Element.downcast as Element.downcast(node)}} gives you the element, or `null` when the node is something else.

What is missing is `null` and never `undefined`. So `element?.getAttribute("class") ?? "none"` is safe.

## Not yet

- You cannot step sideways, only down to the first child. In a list you reach the first item and not the second.
- So you cannot reach anything inside the `<body>` of an HTML page. The first step from `<html>` leads to its `<head>`.
- You cannot read or write text.
- You cannot find elements with CSS selectors.

Until then, open your markup [as XML](#xml-too): there the first step leads to your own element. {{status}} shows what each language can do.

## From a file

{{program read-file}}

## XML too

{{program cook-path as read-xml.js}}

Say `contentType: "application/xml"`. Names then keep the case you wrote.

XML is strict. Close every element, put them all inside one, and quote every attribute: `class="fruit"`.
