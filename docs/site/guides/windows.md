---
title: Windows and engines
order: 3
summary: A window holds one page. Engines decide how much Margen works out about it.
short: A window is one page in memory, with a size and settings. You switch on the engines you need when you open it.
---

{{diagram windows}}

## A window

A window is not something on your screen. It is a page in memory, with the facts a page may ask about: how wide it is, how sharp the screen is, and whether the user likes dark colours.

Change the width and the same page can look different, as on a phone.

## Engines

An engine is a switch you turn on when you open the window.

- **No engine.** Read and change the page, and listen to events.
- **Style.** Adds computed styles.
- **Layout.** Adds the place and size of every box. It needs the style engine too.
- **Animations.** Runs CSS animations and transitions on a clock that only you move. It needs the style engine too.

Layout does not take flexbox, grid or columns in a window yet, and [a few pages stop the program](https://github.com/Daftscientist/margen/blob/main/docs/KNOWN-ISSUES.md) (KI-72).

Paint is not a switch. It is a [part you call yourself](parts.md).

Ask for something whose engine is off and you get a clear error, never a wrong answer.

## Many windows

Open as many as you like. Each has its own page, and they share nothing.

A window goes away when you let go of it. An element you still hold keeps its page alive.

For now, a page with a `<title>`, or one you searched for a list of elements, stays in memory until your program ends.

{{in-your-language settings}}
