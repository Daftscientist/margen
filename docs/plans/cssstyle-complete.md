<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
# cssstyle: what was open, and what happened to it

The first goal of Margen is that every step up to layout is finished, each as a crate that works on its own. This page is the list for [`cssstyle`](../../crates/cssstyle/README.md), which computes the style of every element.

It has every limit that the crate's README, [STUBS.md](../STUBS.md) and [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) named when the work started (main at c5fb2eeaa, 2026-12-28), and the web-platform tests about style that failed. Each line ends in one of these ways:

- **Fixed**: it works, and a test says so.
- **Left out**: decided, with the reason in [DECISIONS.md](../DECISIONS.md) or here.
- **Other owner**: the code that has to change is in another crate or package, which is named.
- **Open**: `cssstyle` has the code, and it is not done yet.

## The Rust API

| Limit | Where it was named | Result |
|---|---|---|
| A shadow root cannot be attached, so its style sheets were never tested | README, STUBS "cssstyle: the CSSOM" | Open. The call itself, `Node::attach_shadow`, comes from `domtree` (package `document-crates`) |
| Forced colours, contrast, reduced motion, pointer and hover cannot be set | README, STUBS "cssstyle" | Open |
| The listeners of a `MediaQueryList` go when its last handle is dropped | README, STUBS "cssstyle: the CSSOM" | Open |
| `computed_typed_value` gives keywords and numbers with a unit; everything else is text | README, STUBS "cssstyle: the CSSOM" and "First pixels" | Open |
| `matchMedia()` is not a method of the `Window` | STUBS "cssstyle: the CSSOM" | Other owner: `margen-bindgen` and `margen`, which make the window's calls in all five languages |
| `getComputedStyle()` gives computed values, not used ones (`width: 50%`) | README, STUBS | Other owner: the layout package after `window-treelayout` |
| Container size queries, anchor positioning, `position-try` | README, STUBS | Other owner: the same layout package |
| `CSSStyleSheet.replace()`, `@import`, `<link>` | README, STUBS | Other owner: `loader-2` |
| Files that style asks for: fonts, background images | README, STUBS | Other owner: `loader-2` |
| `:hover`, `:active` and the other states of a pointer | README, STUBS | Other owner: `pagerun`, which will have the events |
| Animations and transitions | README, STUBS | Works since 2026-12-24 through [`animtimeline`](../../crates/animtimeline/README.md); the README said "planned" |
| Methods on a `Window` and a `Document` | README | Left out: the crate offers free functions, and [`margen`](../../crates/margen/README.md) has the methods ([DECISIONS.md](../DECISIONS.md), "cssstyle: the live CSSOM without a render tree") |
| Page boxes and pagination when printing | STUBS "cssstyle" | Other owner: `boxlayout` |
| Style sheets inserted before the style layer is registered are not seen | STUBS "cssstyle" | Left out: `domtree` works without style, and the order is documented at `STYLE_LAYER` |
| Conversions from style values to paint objects do not link | STUBS "cssstyle" | Other owner: `paintcompose`. Nothing in the crate's API reaches them |
| An edit makes every element compute its style again | STUBS "cssstyle", "stylecompose" | Other owner: `stylecompose`, whose composer restyles only what changed |

## The engine code

| Limit | Where it was named | Result |
|---|---|---|
| `.foo-*` rules are checked for every element | STUBS "Selectors" | Open |
| `:has-slotted()` does not restyle | STUBS "Selectors" | Open |
| `:visited` inside `:is()` in the prelude of `@scope` never matches | STUBS "Selectors" | Open |
| A script test about `2ch`, one about invalid registered values, and the font unit cycles | KNOWN-ISSUES KI-19, KI-22, KI-24 | Open for KI-22 and KI-24. KI-19 is left out: the page expects a font that is not in the test fonts |

## The script tests

[gaps/script-style.md](gaps/script-style.md) sorts the 6,998 script tests of the style directories that failed at the start into groups 430 to 453, each with its owner. The groups that `cssstyle` can change, alone or with the parser, are 440 to 453: 850 tests.

Of the groups of [script-css-parsing.md](gaps/script-css-parsing.md) (package `document-crates`), 421 is `cssstyle`'s, and 418 to 420 need the parser first.

## The engine tests

The reference tests compare two pictures. 48 fail in "CSS cascade, values and syntax" and 48 in "CSS selectors".

| Tests | Cause | Result |
|---|---|---|
| 19 of `css-values/calc-size/` | `calc-size()` | Other owner: layout ([group](gaps/css-calc-size.md)) |
| 6 of `css-conditional/at-supports-*` | `at-rule()` and namespaces in `@supports` | Other owner: `cssparse` |
| 22 of `css-pseudo/marker-*` | Properties of `::marker` | Open: to be read one by one |
| 7 of `css-pseudo/slider/` | `::slider-*` | Other owner: `rendertree` |
| `css-shadow/` (6) | `:has-slotted()`, `:host:has()`, `::part()` in layers | Open |
| `css-variables/` (3), `css-cascade`, `css-conditional/container-queries/` (3) | Not known | Open: to be read one by one |
| The rest: `ch` and `ic` units, scroll bars, SVG images | Fonts, layout and images | Other owner: `textshape`, `boxlayout`, `svgdom` |
