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

Call `Element.downcast(node)` to use it as an element. You get `null` when it is not one.

## How far you can walk

There is no step sideways yet. In an HTML page the first step from `<html>` always leads to its `<head>`, so you cannot reach the text of the page. In XML you can follow the first branch all the way down, as [below](#xml-too).

## From a file

{{program read-file}}

## XML too

{{program cook-path}}

Say `contentType: "application/xml"` and names keep their case.
