---
title: Find and read
group: Tasks
order: 1
summary: Find elements with CSS selectors and read them.
short: Ask the document for what matches a CSS selector. You get the first match, or all of them.
search: get, element, body, read, text, query, selector, parse
---

{{program find}}

## One or many

{{Document.querySelector}} gives the first match, or `null`. {{Document.querySelectorAll}} gives a list: loop over it, index it, or spread it into an array.

Both also work on an element, and then look only inside it.

## Look around

- {{Element.closest}} goes up to the nearest match.
- {{Element.children}} are the elements inside. {{Element.nextElementSibling}} is the one after.
- {{Node.textContent}} is all the text inside.
- {{Element.getAttribute}} reads an attribute. It is `null` when the attribute is not there.
- {{Element.classList}} holds the classes, and {{DOMTokenList.contains}} looks for one.

## Kinds of element

Every element has the class of its tag. A link is an `HTMLAnchorElement` and has a {{HTMLAnchorElement.href}}, as in a web page.

## XML too

Say `contentType: "application/xml"` when you open the window. Names then keep the case you wrote, and a mistake is not repaired.
