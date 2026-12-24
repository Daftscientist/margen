---
title: Use one part
order: 8
summary: Each step of the engine is a Rust crate you can use alone.
short: Margen is built from small Rust packages, called crates. Take only the one you need.
---

{{crates}}

## Why parts

A checker needs CSS and nothing else. An indexer needs HTML and no styles. A part on its own is smaller, builds faster and starts faster.

## How they fit

Each part uses only the parts before it. The part that reads CSS knows nothing about pages. The part that draws knows nothing about HTML.

## Try one

Rust has [examples of single parts](rust/parts.md). The other languages get the whole window.
