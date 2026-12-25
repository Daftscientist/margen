# The document crates: what was open, and what happened to it

The first goal of Margen is that every step up to layout is finished, each as a crate that works on its own. This page is the list for the four crates at the start of the pipeline: [`htmlparse`](../../crates/htmlparse/README.md) (HTML text to tokens), [`markdom`](../../crates/markdom/README.md) (tokens to a document), [`domtree`](../../crates/domtree/README.md) (the document) and [`cssparse`](../../crates/cssparse/README.md) (CSS text to values, rules and selectors).

It has every limit that their READMEs, [STUBS.md](../STUBS.md) and [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) named when the work started (main at 27f39406b, 2026-12-25), and the web-platform tests that failed because of them. Each line ends in one of three ways:

- **Fixed**: it works, and a test says so.
- **Left out**: decided, with the reason in [DECISIONS.md](../DECISIONS.md).
- **Other owner**: the code that has to change is in another crate or package, which is named.
- **Open**: still to do in this package.

## The Rust APIs

| Crate | Limit | Where it was named | Result |
|---|---|---|---|
| `htmlparse` | Tokens have no source positions | README | Open |
| `htmlparse` | Parse errors are not reported | README | Open |
| `markdom` | Takes text only: bytes in an unknown encoding cannot be parsed, and `<meta charset>` is not read | README, STUBS "`TextResourceDecoder` for HTML" | Open |
| `markdom` | `<noscript>` is always parsed as if scripts do not run | README of `margen` | Open |
| `domtree` | `querySelectorAll` gives a count, not the elements | README | Open |
| `domtree` | A shadow root cannot be attached | STUBS "Shadow roots" | Open |
| `cssparse` | A parsed value cannot be walked, only read as text | README | Open |
| `cssparse` | Rules inside `@media`, `@supports` and `@layer` are not returned | README | Open |

## The engine code in these crates

| Crate | Limit | Where it was named | Result |
|---|---|---|---|
| `domtree` | A document with a `<title>` is never freed | STUBS "A page with a title is never freed" | Open |
| `domtree` | A document searched with `querySelectorAll` is never freed | STUBS "`querySelectorAll` keeps the page alive" | Open |
| `markdom` | `setRangeText()` replaces nothing on a control that was never shown | STUBS | Open |
| `domtree` | Style sheets inserted before the style layer is registered are not seen | STUBS | Open |
| `domtree` | The layers above the DOM (style, boxes, animation, loading) answer as if they were absent | STUBS "The DOM layers the crates leave null" | Other owner: each layer is registered by the crate that has it (`cssstyle`, `rendertree`, `animtimeline`, `resload`); that is the design, not a gap |
| `domtree` | The callback of a `MutationObserver` never runs; `slotchange` and `toggle` events do not come | STUBS, [group 304](gaps/script-dom-html.md#304) | Other owner: `margen` (the `Window` runs no event loop) |
| `domtree` | `Settings.cpp` has the defaults of every port | STUBS "Generated settings" | Other owner: the package `crate-settings` |
| `cssparse` | The table of CSS property names is here, not in `webnames` | STUBS | Open |
| `cssparse` | Three entries of the sanitizer's ignore list are for the CSS parser and the DOM | STUBS "`.depot/ubsan.supp`" | Open |
| `cssparse` | CSS features that the whole engine turns on are off in a crate built alone | STUBS | Other owner: the package `crate-settings` |
| `cssparse` | Values that parse, compute and serialize, but that layout, text or painting do not use yet | STUBS "CSS values kept for the computed value only", "CSS values of part C" | Other owner: `boxlayout`, `textshape` and `rendertree`, as each row there says. Nothing is missing in the parser |
| `cssparse` | `.foo-*` rules are checked for every element; `:has-slotted()` does not restyle; `:visited` in `:is()` in `@scope` | STUBS "Selectors" | Other owner: `cssstyle` (rule buckets, invalidation and the scope roots are there) |
| `domtree` | `<dialog>`, submitting a form over the network, the Tab key, attributes of processing instructions | STUBS "The DOM and HTML through the `Window`" | Left out, decided before this package ([DECISIONS.md](../DECISIONS.md)) |

## The web-platform tests

The failing script tests of `dom/`, `domparsing/`, `html/syntax/`, `html/dom/`, `css/css-syntax/`, `css/cssom/` and the `parsing/` directories of CSS, by cause. The counts are from the script tests of [`tests/wpt/script/`](../../tests/wpt/script/README.md).

| Cause | Tests | Crate | Result |
|---|---|---|---|
| Colours: a missing component (`none`) is lost in relative colours, a powerless component is not made missing, `hsl()` and `hwb()` with `none` are written without `%` | about 640 | `cssparse`, `gfxtypes` | Open |
| `border-*-radius` shorthands for a side, `border-clip`, `box-shadow-*` longhands | about 200 | `cssparse`, `cssstyle` | Open |
| CSS Gaps (`column-rule`, `row-rule`) | about 900 | - | Other owner: the package `gap-decorations` |
| `color-layers()` | 170 | - | Open |
| Members that the C interface does not have | about 9,600 | - | Other owner: `margen-bindgen` (groups 304 and 321 to 324) |
| Pages that need another file (character sets, links, frames) | about 60 | - | Other owner: the package `loader-2` |
| Values that need a laid out element | about 700 | - | Other owner: the package `window-treelayout` |
