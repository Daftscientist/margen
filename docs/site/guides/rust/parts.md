---
title: Use one part
group: Rust and Margen
order: 1
summary: Take a single crate of the engine.
short: Each step of the engine is a crate. Add only the one you need.
search: requestAnimationFrame, animation, crate
---

{{program css-check}}

This program uses `cssparse` and nothing else. It has no page and no window.

## Step an animation

{{program animate}}

You hold the clock. Say what time it is, and read how the page looks at that moment.

## Add one

```sh
cargo add cssparse --path ~/margen/crates/cssparse
```

[Use one part](../parts.md) lists every crate you can take.
