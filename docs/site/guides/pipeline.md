---
title: From HTML to a picture
order: 2
summary: The five steps between HTML and a picture, and where you can step in.
short: HTML becomes a tree, the tree gets styles, the styles give every box a place, and the boxes are drawn. You can stop after any step.
---

{{diagram pipeline}}

## HTML

The text you start with. Mistakes are fine: Margen repairs them the way browsers do.

## Document

The HTML becomes a **tree**. Every element, such as `<p>` or `<a>`, is a node of the tree. People call this tree the DOM.

You can find nodes, change them and listen to them.

## Style

Margen works out which CSS rules win for each element. The result is the element's **computed style**: one final value for every property.

## Layout

Every element gets a box with a place and a size. Text is broken into lines here.

## Paint

The boxes become drawing commands, such as "fill this rectangle". Margen can turn them into a PNG, or hand them to your own renderer.

## Only what you ask for

Reading HTML does not need styles. Styles do not need layout. Each step runs only when you ask for its result, so small jobs stay fast.

{{in-your-language read find}}
