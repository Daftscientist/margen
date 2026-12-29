---
title: Loading
order: 5
summary: Margen asks your code for each file a page needs. You decide what it may have.
short: Margen has no network. When a page needs a style sheet, a font or a picture, it asks your code for it.
search: files, stylesheet, image, font, download, hook, fetch
---

{{diagram loading}}

## You are the network

A browser fetches every file a page names. Margen asks a function of yours, the **hook**. It gets an address and answers with the file, from a folder, a cache or the web, or says no.

Give the window the `Load` engine with your hook, then wait until the page is loaded. Without `Load`, Margen asks for nothing.

## What it asks for

- Style sheets, and the sheets they import.
- Fonts, when text is measured with them.
- Pictures, in the page and in its styles.

Files written into the page as a `data:` address never reach your hook. Other pages, scripts and SVG symbols from other files are not loaded.

## Addresses

A page may name its files by a short address, such as `theme.css`. Give the window a **base address** and your hook gets full ones.

## Pages you do not trust

A page decides what it asks for, so read files only from the folder you mean. Margen limits how much a page may load, and for how long. You can add rules on top, such as a list of hosts.

A file that fails does not stop the page. It goes on without it, like in a browser.

## The same page again

A **recording** keeps every answer. Play it back, and the page loads the same way each time, with no network.

{{in-your-language files}}
