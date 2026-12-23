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

{{Document.querySelector}} gives an `Option`: `None` means that nothing matched. {{Document.querySelectorAll}} gives a list, which may be empty.

Both also work on an element, and then look only inside it.

## Look around

- {{Element.closest}} goes up to the nearest match.
- {{Element.firstElementChild}} and {{Element.nextElementSibling}} walk the elements.
- {{Node.textContent}} is all the text inside. It is `None` only for a node that cannot hold text, such as a document.
- {{Element.getAttribute}} reads an attribute. It is `None` when the attribute is not there.
- {{Element.className}} is all the classes, and {{DOMTokenList.contains}} looks for one.

## Kinds of element

A link has a `href` and an input has a `value`. Use `downcast` to get at them, as the [cookbook](cookbook.md) does for links.
