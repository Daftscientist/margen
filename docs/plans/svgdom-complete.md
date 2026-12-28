# Plan: finish `svgdom`

What was open about SVG when this package started (2026-12-28), why, and what became of it. How SVG is laid out and drawn is in [svgdom.md](svgdom.md).

## Numbers

Before: the engine workflow of `main` at `e7ecfbeb` (2026-12-25).

| Suite | Before | After |
|---|---:|---:|
| Web-platform-tests of the engine job, `svg/` (1,080) | 951 | not run yet |
| WebKit LayoutTests, `svg/` (451) | 410 | not run yet |
| Script tests, `svg/` without `svg/animations` (394 pages) | 875 | not run yet |
| Script tests, `svg/animations` (274) | 9 | SMIL is off by decision |

The 2,733 script results that are not a pass, by what stands in their way:

| Results | Cause | Owner |
|---:|---|---|
| 1,987 | The SVG DOM is not in the API of the five languages: no `SVGElement`, no `baseVal`, no `getBBox()` | this package |
| 234 | The CSS property `d` | off, as in WebKit |
| 167 | The Window's Layout engine cannot lay out an `<svg>` | `window-treelayout` |
| 140 | One or a few tests each: `attributeStyleMap` (about 60), presentation attributes for `transform`, computed sizes of elements without a box, script elements that would have to run | see the table |
| 90 | The SVG 2 path data API (`getPathData()` and the rest) | see the table |
| 50 | Tests that wait for a load, a navigation or a server | `loader-2`, `pagerun` |
| 50 | What is at a point (`elementFromPoint`) | `window-treelayout` |
| 14 | Interfaces of the page (`MouseEvent`, `Selection`) and the SMIL clock | `pagerun`; SMIL is off |

## Every open limit

"Result" is one of: fixed, belongs to another package, or left out by a decision.

| Limit | Where it was written | Cause | Result |
|---|---|---|---|
| The SVG DOM is missing from Rust, C, C++, Python and Bun | script tests, BINDINGS.md section 17 | `margen-bindgen` had no group for the SVG interfaces | in work: the `svg` group |
| Filter primitives build no effect without a render layer | crate README, STUBS | The effect classes draw, and live in `paintlist`, which `svgdom` may not use | in work |
| SMIL animations do not run | crate README, STUBS | Scope of the project | left out by decision ([svgdom.md](svgdom.md)) |
| The CSS property `d` | crate README, engine and script tests | WebKit has it switched off | left out by decision; the switch belongs to `crate-settings` |
| SVG documents by URL (`<use>`, gradients and patterns from another file) | STUBS, 7 engine tests | `CachedSVGDocument.cpp` is in no crate | `loader-2` |
| SVG through the `Window`: layout | STUBS, 167 script results | The Layout engine refuses `<svg>` | `window-treelayout` |
| SVG through the `Window`: drawing | STUBS | `record` is not on the `Window` | `paintcompose` |
| `<tref>` before its text | STUBS | DOM mutation events are off | left out by decision; SVG 2 has no `<tref>` |
| SVG elements outside an `<svg>` take no part in animations | STUBS | They have no computed style there | `animtimeline` |
| `color-interpolation-filters` without the composer | STUBS | The value comes from the style layer | `stylecompose` |
| `param()` and `link-parameters` (23 engine tests) | svgdom.md | CSS values and functions that WebKit does not have | `cssparse` |
| SVG 2 text in lines (11 engine tests) | svgdom.md | WebKit does not have `inline-size` for SVG text | `boxlayout` |
| `<foreignObject>` as a stacking context, isolation at the outermost `<svg>` (13 engine tests) | svgdom.md | Decided where layers are made | `rendertree`, outside `rendering/svg` |
| `context-fill` and `context-stroke` (about 12) | svgdom.md | New CSS values, then the painters | `cssparse`, `paintcompose` |
| SVG images with a size of their own in `<image>` (5) | svgdom.md | Layout of the image | `boxlayout`, `paintcompose` |
| The path command `B` (3) | svgdom.md | The path parser does not know it | to decide |
| `getPathData()`, `setPathData()`, `getPathSegmentAtLength()` (90 script results) | script tests | WebKit does not have them | to decide |

## Order

1. The `svg` group of the C interface and of the four languages above it.
2. The filter primitives.
3. Failing tests of `svgdom`, the ones that fix most first.
