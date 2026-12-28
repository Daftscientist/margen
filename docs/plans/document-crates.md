# The document crates: what was open, and what happened to it

The first goal of Margen is that every step up to layout is finished, each as a crate that works on its own. This page is the list for the four crates at the start of the pipeline: [`htmlparse`](../../crates/htmlparse/README.md) (HTML text to tokens), [`markdom`](../../crates/markdom/README.md) (tokens to a document), [`domtree`](../../crates/domtree/README.md) (the document) and [`cssparse`](../../crates/cssparse/README.md) (CSS text to values, rules and selectors).

It has every limit that their READMEs, [STUBS.md](../STUBS.md) and [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) named when the work started (main at 27f39406b, 2026-12-25), and the web-platform tests that failed because of them. Each line ends in one of three ways:

- **Fixed**: it works, and a test says so.
- **Left out**: decided, with the reason in [DECISIONS.md](../DECISIONS.md).
- **Other owner**: the code that has to change is in another crate or package, which is named.

## The Rust APIs

| Crate | Limit | Where it was named | Result |
|---|---|---|---|
| `htmlparse` | Tokens have no source positions | README | Fixed: `tokenize_spanned` |
| `htmlparse` | Parse errors are not reported | README | Left out: WebKit's tokenizer repairs markup without noting it, and only checkers would use the list |
| `markdom` | Takes text only: bytes in an unknown encoding cannot be parsed, and `<meta charset>` is not read | README, STUBS "`TextResourceDecoder` for HTML" | Fixed: `parse_html_bytes` and `declared_encoding` |
| `markdom` | `<noscript>` is always parsed as if scripts do not run | README of `margen` | Left out: the crates never run a page's scripts, and the standard asks for this then |
| `domtree` | `querySelectorAll` gives a count, not the elements | README | Fixed: `Node::query_selector_all` |
| `domtree` | A shadow root cannot be attached | STUBS "Shadow roots" | Fixed: `Node::attach_shadow` and `Node::shadow_root` |
| `cssparse` | A parsed value cannot be walked, only read as text | README | Fixed: `parse_value_components` and `parse_component_values` |
| `cssparse` | Rules inside `@media`, `@supports` and `@layer` are not returned | README | Fixed: `Rule::rules`, with `Rule::prelude` for what stands before the block |

## The engine code in these crates

| Crate | Limit | Where it was named | Result |
|---|---|---|---|
| `domtree` | A document with a `<title>` is never freed | STUBS "A page with a title is never freed" | Fixed: `a_document_with_a_title_is_freed` in `crates/markdom/tests/parse.rs` |
| `domtree` | A document searched with `querySelectorAll` is never freed | STUBS "`querySelectorAll` keeps the page alive" | Fixed: `a_searched_document_is_freed` in `crates/domtree/tests/tree.rs` |
| `markdom` | `setRangeText()` replaces nothing on a control that was never shown | STUBS | Fixed |
| `domtree` | Style sheets inserted before the style layer is registered are not seen | STUBS | Left out: `domtree` works without style, and the order is documented in `cssstyle` |
| `domtree` | The layers above the DOM (style, boxes, animation, loading) answer as if they were absent | STUBS "The DOM layers the crates leave null" | Other owner: each layer is registered by the crate that has it (`cssstyle`, `rendertree`, `animtimeline`, `resload`); that is the design, not a gap |
| `domtree` | The callback of a `MutationObserver` never runs; `slotchange` and `toggle` events do not come | STUBS, [group 304](gaps/script-dom-html.md#304) | Other owner: `margen` (the `Window` runs no event loop) |
| `domtree` | `Settings.cpp` has the defaults of every port | STUBS "Generated settings" | Other owner: the package `crate-settings` |
| `cssparse` | The table of CSS property names is here, not in `webnames` | STUBS | Left out: WebKit generates it in one file with what the parser does for each property |
| `cssparse` | The sanitizer's ignore list has entries for the CSS parser, layout and WTF | STUBS "`.depot/ubsan.supp`" | Fixed for the CSS parser, which was the only entry about these four crates. Other owner for the rest: `margen-wtf` and `boxlayout` |
| `cssparse` | CSS features that the whole engine turns on are off in a crate built alone | STUBS | Other owner: the package `crate-settings` |
| `cssparse` | Values that parse, compute and serialize, but that layout, text or painting do not use yet | STUBS "CSS values kept for the computed value only", "CSS values of part C" | Other owner: `boxlayout`, `textshape` and `rendertree`, as each row there says. Nothing is missing in the parser |
| `cssparse` | `.foo-*` rules are checked for every element; `:has-slotted()` does not restyle; `:visited` in `:is()` in `@scope` | STUBS "Selectors" | Other owner: `cssstyle` (rule buckets, invalidation and the scope roots are there) |
| `domtree` | `<dialog>`, submitting a form over the network, the Tab key, attributes of processing instructions | STUBS "The DOM and HTML through the `Window`" | Left out, decided before this package ([DECISIONS.md](../DECISIONS.md)) |

## The web-platform tests

The failing script tests of `dom/`, `domparsing/`, `html/syntax/`, `html/dom/`, `css/css-syntax/`, `css/cssom/` and the `parsing/` directories of CSS, by cause. The counts are from the script tests of [`tests/wpt/script/`](../TESTING.md#running-a-page-under-bun).

| Cause | Tests | Crate | Result |
|---|---|---|---|
| Colours: a missing component (`none`) is lost in relative colours, a powerless component is not made missing, `hsl()` and `hwb()` with `none` are written without `%` | about 640 | `cssparse`, `gfxtypes` | Fixed, with a change in `gfxtypes`. What is left is [group 417](gaps/script-css-parsing.md#417) |
| `border-*-radius` shorthands for a side, `border-clip`, `box-shadow-*` longhands | about 200 | `cssparse`, `cssstyle` | Other owner: `cssstyle` and a painter; not in WebKit 2.54.3 ([group 415](gaps/script-css-parsing.md#415)) |
| CSS Gaps (`column-rule`, `row-rule`) | 1,392 | - | Other owner: the package `gap-decorations`, which has fixed them ([group 414](gaps/script-css-parsing.md#414)) |
| `color-layers()` | 170 | - | Other owner: the package `crate-settings` ([group 416](gaps/script-css-parsing.md#416)) |
| Members that the C interface does not have | about 9,600 | - | Other owner: `margen-bindgen` (groups 304 and 321 to 324) |
| Pages that need another file (character sets, links, frames) | about 60 | - | Other owner: the package `loader-2` ([group 410](gaps/script-css-parsing.md#410)) |
| Values that need a laid out element | about 700 | - | Other owner: the package `window-treelayout` |
| How values, rules, selectors and shorthands are written; `@page` descriptors; `.foo-*`; both axes of a position; numbers kept as floats | about 200 | `cssparse`, `domtree` | Fixed. What is left on purpose is [group 423](gaps/script-css-parsing.md#423) |
| Form controls: a changed input type, `valueAsNumber`, options in groups, images of a form; `dir=auto` through slots | 14 | `domtree` | Fixed ([groups 300 and 305](gaps/script-dom-html.md#300)) |

**Result.** 1,067 more script tests pass than on `main`, and none that passed fails (259,379 to 260,446 of 322,346). In the CSS directories above, the failures went from 3,787 to 1,551, of which 1,392 were gap decorations; in the DOM and HTML, those with a cause in the engine went from 108 to 9. Of the 1,067, about 620 are colours, most of which need the change in `gfxtypes`, and 208 are `<input type=color>`, which need a setting of the window.

Every test of these directories that still fails is in a group with its cause: groups 300 to 346 for the [DOM and HTML](gaps/script-dom-html.md), groups 410 to 424 for [CSS syntax, the CSSOM and CSS parsing](gaps/script-css-parsing.md).
