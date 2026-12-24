---
title: Change a page
group: Tasks
order: 2
summary: Make, move and remove elements, and write HTML back.
short: Make an element, give it text and attributes, and append it. Read back what you like.
search: add, remove, set, class, attribute, text, element
---

{{program change}}

## Text or HTML

{{Node.textContent=}} writes plain text. Anything that looks like HTML in it stays text, so it is safe for what users type.

{{program inner-html}}

{{Element.innerHTML=}} parses HTML, and repairs it on the way.

## An element has one place

Append an element again and it moves. {{Node.cloneNode}} makes a copy.

## Attributes and classes

An attribute without a value, such as `disabled`, is an empty string. Python's `True` is not a string, so write `""`.

{{DOMTokenList.add}} takes as many classes as you like.

{{HTMLElement.dataset}} holds the `data-` attributes: `card.dataset["price"] = "3"`. A name that is not there reads as `""`.
