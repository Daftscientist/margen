---
title: Find and read
group: Tasks
order: 1
summary: Find elements with CSS selectors and read them.
short: Ask the document for what matches a CSS selector. You get the first match, or all of them.
search: get, element, body, read, text, query, selector, beautifulsoup, parse
---

{{program find}}

## One or many

{{Document.querySelector}} gives the first match, or `None`. {{Document.querySelectorAll}} gives a sequence: loop over it, index it, or ask for its `len`.

Both also work on an element, and then look only inside it.

## Look around

- {{Element.closest}} goes up to the nearest match.
- {{Element.children}} are the elements inside. {{Element.nextElementSibling}} is the one after.
- {{Node.textContent}} is all the text inside.
- {{Element.getAttribute}} reads an attribute. Test with `is None`: an empty attribute is `""`, which is false too.
- {{Element.classList}} holds the classes, and `in` looks for one.

## Kinds of element

Every element has the class of its tag. A link is a `margen.HTMLAnchorElement` and has a {{HTMLAnchorElement.href}}, so there is nothing to convert.

## XML too

Say `content_type="application/xml"` when you open the window. Names then keep the case you wrote, and a mistake is not repaired.
