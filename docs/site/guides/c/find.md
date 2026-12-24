---
title: Find and read
group: Tasks
order: 1
summary: Find elements with CSS selectors and read them.
short: Ask the document for what matches a CSS selector. The result comes back through the last argument.
search: read, text, query
---

{{program find}}

## One or many

{{Document.querySelector}} gives an element, or `NULL` when nothing matched. {{Document.querySelectorAll}} gives a list, which may be empty.

## Look around

- {{Element.closest}} goes up to the nearest match.
- {{Element.firstElementChild}} and {{Element.nextElementSibling}} walk the elements.
- {{Node.textContent}} is all the text inside.
- {{Element.getAttribute}} reads an attribute. The string's `data` is `NULL` when the attribute is not there.
- {{Element.className}} is all the classes in one string.

## Views of one object

An element is also a node. `margen_element_as_node` lets you use it as one, and gives you nothing extra to release.

Go the other way with a `_downcast` function. It gives `NULL` when the object is not of that kind.
