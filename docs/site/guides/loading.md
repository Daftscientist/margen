---
title: Loading files
order: 5
summary: Margen never fetches anything. You decide what a page may have.
short: Margen has no network. When a page needs a style sheet, your code gets it and puts it in the page.
---

{{diagram loading}}

## You are the network

A browser fetches every file a page names. Margen fetches none. Nothing leaves your program unless you send it, so a strange page cannot reach your files or your network.

## What works without you

- Styles inside the page: `<style>` and `style="..."`.
- Files written into the page as a `data:` address.

## What you bring

Find the `<link>`, get its file from a folder, a cache or the web, and put a `<style>` in its place. The page restyles itself.

## Addresses

A page may name its files by a short address, such as `theme.css`. Give the window a **base address** and Margen turns short addresses into full ones.

{{in-your-language files}}
