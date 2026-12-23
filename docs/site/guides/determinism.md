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

## The one thing to watch: fonts

Text is measured with fonts. Another computer may have other fonts, and then lines break in other places. Bring the font files along and point Margen at them.

## Good for tests

Draw a page, keep the picture, and compare it with the next one. A difference means that the page changed, not the weather.

{{in-your-language settings}}
