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

{{Element.innerHTML=}} parses HTML, and repairs it on the way.

## Classes

{{program classes}}

A few functions take a list of strings, a `margen_str_slice`. It is an array and its length.

## An element has one place

Append an element again and it moves. {{Node.cloneNode}} makes a copy.

{{Node.appendChild}} also gives the node back. That is a reference of its own, so release it.
