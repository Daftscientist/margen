---
title: Find and read
group: Tasks
order: 1
summary: Find elements with CSS selectors and read them.
short: Ask the document for what matches a CSS selector. You get the first match, or all of them.
search: downcast, read, text, query
---

{{program find}}

## One or many

{{Document.querySelector}} gives a `std::optional`, which is empty when nothing matched. {{Document.querySelectorAll}} gives a list, which may have no items.

Both also work on an element, and then look only inside it.

## Look around

- {{Element.closest}} goes up to the nearest match.
- {{Element.firstElementChild}} and {{Element.nextElementSibling}} walk the elements.
- {{Node.textContent}} is all the text inside. It is empty only for a node that cannot hold text, such as a document.
- {{Element.getAttribute}} reads an attribute. It is empty when the attribute is not there.
- {{Element.className}} is all the classes, and {{DOMTokenList.contains}} looks for one.

## Kinds of element

Use `margen::HTMLInputElement::downcast` and its relatives to get at what one kind of element adds. The [cookbook](cookbook.md) does it for links, tables and forms.
