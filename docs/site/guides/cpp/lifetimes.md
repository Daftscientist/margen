---
title: Objects and lifetimes
group: C++ and Margen
order: 1
summary: What owns what, and when it goes away.
short: Every object frees itself. Copy, move and return them like any value.
search: ownership, memory, raii, destructor, free, leak
---

{{program raii}}

## Handles

An `Element` in your code is a handle to an element of the page. Copy it and both handles stand for the same element, which `==` confirms.

## What keeps a page alive

The window, and every handle you hold. When the last one goes, the page goes.

## Strings

Functions take a `std::string_view` and give a `std::string` of your own.
