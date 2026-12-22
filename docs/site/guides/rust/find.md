---
title: Find and read
group: Tasks
order: 1
summary: Find elements with CSS selectors and read them.
short: Ask the document for what matches a CSS selector. You get the first match, or all of them.
---

{{program find}}

## One or many

{{Document.querySelector}} gives an `Option`: `None` means that nothing matched. {{Document.querySelectorAll}} gives a list, which may be empty.

Both also work on an element, and then look only inside it.

## Look around

- {{Element.closest}} goes up to the nearest match.
- {{Element.firstElementChild}} and {{Element.nextElementSibling}} walk the elements.
- {{Node.textContent}} is all the text inside.

## Kinds of element

A link has a `href` and an input has a `value`. Use `downcast` to get at them, as the [cookbook](cookbook.md) does for links.
