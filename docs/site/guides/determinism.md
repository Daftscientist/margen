---
title: Same in, same out
order: 6
summary: Why the same page gives the same result every time.
short: Margen reads no clock, no network and no screen by itself. The same HTML and the same settings give the same answer.
---

{{diagram same}}

Every language in these docs draws this picture when the docs are tested. All the files must be the same, byte for byte.

## You choose the facts

A browser asks the computer how big the screen is and which theme is on. Margen asks you.

What you do not say has a fixed answer: 1280 by 720, light, one pixel per dot.

## You hold the clock

Animations do not run by themselves. You say what time it is, and Margen says how the page looks at that moment.

## Fonts come with Margen

Text is measured with fonts that Margen carries with it, not with the computer's own. So lines break in the same places on every machine.

## Good for tests

Draw a page, keep the picture, and compare it with the next one. A difference means that the page changed, not the weather.

{{in-your-language settings}}
