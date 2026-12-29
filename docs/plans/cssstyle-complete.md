<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
# cssstyle: what was open, and what happened to it

The first goal of Margen is that every step up to layout is finished, each as a crate that works on its own. This page is the list for [`cssstyle`](../../crates/cssstyle/README.md), which computes the style of every element.

It has every limit that the crate's README, [STUBS.md](../STUBS.md) and [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) named when the work started (main at c5fb2eeaa, 2026-12-28), and the web-platform tests about style that failed. Each line ends in one of these ways:

- **Fixed**: it works, and a test says so.
- **Left out**: decided, with the reason in [DECISIONS.md](../DECISIONS.md) or here.
- **Other owner**: the code that has to change is in another crate or package, which is named.

## The Rust API

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| A shadow root cannot be attached, so its style sheets were never tested | README, STUBS "cssstyle: the CSSOM" | The Rust API had no call that attaches one | **Fixed.** `Element::attach_shadow` of `domtree`'s web API attaches one, and `cssom::style_sheets`, `adopted_style_sheets` and `set_adopted_style_sheets` take it. Tests: `tests/shadow.rs`. The same call on `Node` comes with package `document-crates` |
| Forced colours, contrast, reduced motion, pointer and hover cannot be set | README, STUBS "cssstyle" | The environment without a window answered with fixed values | **Fixed.** Fields of `Environment`. Tests: `tests/environment.rs`. The colours of a page in forced colours are replaced by the program that paints ([DECISIONS.md](../DECISIONS.md), "cssstyle is complete") |
| The listeners of a `MediaQueryList` go when its last handle is dropped | README, STUBS "cssstyle: the CSSOM" | The document did not hold on to a list that had a listener | **Fixed.** A listener stays until it is removed or the document is gone. Tests: `tests/conditional.rs` |
| `computed_typed_value` gives keywords and numbers with a unit; everything else is text | README, STUBS "cssstyle: the CSSOM" and "First pixels" | The C interface passed on two of the types | **Fixed.** Every type of CSS Typed OM level 1: keywords, numbers with a unit, calculations, transforms, images and unparsed values. What stays text (colours, lists, shadows, strings) has no type in the specification: it is a plain `CSSStyleValue`. Tests: `tests/computed.rs` |
| Contrast, reduced motion, forced colours and pointers cannot be set on a `Window` | `WindowInit` | The `Environment` of the crate has them, `WindowInit` does not | Other owner: `margen-bindgen` and `margen` |
| `matchMedia()` is not a method of the `Window` | STUBS "cssstyle: the CSSOM" | The `Window` of the web API does not have the call yet | Other owner: `margen-bindgen` and `margen`, which make the window's calls in all five languages |
| `getComputedStyle()` gives computed values, not used ones (`width: 50%`) | README, STUBS | A used value comes from the size of a box | Other owner: the layout package after `window-treelayout` |
| Container size queries, anchor positioning, `position-try` | README, STUBS | They ask for the size and place of a box | Other owner: the same layout package |
| `@import`, `<link>` | README, STUBS | The crate has no loader of its own | Works since 2026-12-29 in a `Window` with the `Load` engine ([LOADING.md](../LOADING.md)), made by package `loader-2` |
| `CSSStyleSheet.replace()` | README, STUBS | It returns a promise, which the web API does not have yet | Other owner: `margen-bindgen`. `replace_sync` works |
| Files that style asks for: fonts, background images | README, STUBS | The crate has no loader of its own | Works since 2026-12-29 in a `Window` with the `Load` engine, made by package `loader-2` |
| `:hover`, `:active` and the other states of a pointer | README, STUBS | Nothing sends pointer events to the document | Other owner: `pagerun`, which will have the events |
| Animations and transitions | README, STUBS | They are driven by a clock, which this crate does not have | Works since 2026-12-24 through [`animtimeline`](../../crates/animtimeline/README.md); the README said "planned" |
| Methods on a `Window` and a `Document` | README | A method belongs to the crate that defines the type, and that is another one | Left out: the crate offers free functions, and [`margen`](../../crates/margen/README.md) has the methods ([DECISIONS.md](../DECISIONS.md), "cssstyle: the live CSSOM without a render tree") |
| Page boxes and pagination when printing | STUBS "cssstyle" | Pages are made by the layout | Other owner: `boxlayout` |
| Style sheets inserted before the style layer is registered are not seen | STUBS "cssstyle" | A sheet is handed to style when it is inserted, and before that there is none | Left out: `domtree` works without style, and the order is documented at `STYLE_LAYER` |
| Conversions from style values to paint objects do not link | STUBS "cssstyle" | They need the painting types, which are in a crate above this one | Other owner: `paintcompose`. Nothing in the crate's API reaches them |
| An edit makes every element compute its style again | STUBS "cssstyle", "stylecompose" | Without a render tree the driver drops all its styles when the document changes | Other owner: `stylecompose`, whose composer restyles only what changed |

## The engine code

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| `.foo-*` rules are checked for every element | STUBS "Selectors" | The lists of rules are looked up by one whole name, and a prefix matches many | **Left out** ([DECISIONS.md](../DECISIONS.md), "cssstyle is complete"): it is only about speed, and the bucket would cost every other page |
| `:has-slotted()` does not restyle | STUBS "Selectors" | A note that was no longer true | **Fixed**: it does; there was no test. Tests: `tests/shadow.rs`. A slot with only an empty slot no longer matches either (`domtree`, `SelectorChecker.cpp`) |
| `:visited` inside `:is()` in the prelude of `@scope` never matches | STUBS "Selectors" | The start of a scope was matched for one state of the link only | **Fixed.** Tests: `tests/style.rs` |
| `background-position-x` and `-y` with only `x-start`, `x-end`, `y-start` or `y-end` compute to 0% or 100% | STUBS "cssstyle: overflow: clip next to a scrolling axis" | The keyword becomes a side of the box when the style is computed | **Left out** ([DECISIONS.md](../DECISIONS.md), 2026-12-22 "overflow: clip stays clip next to a scrolling axis"): four tests want the keyword kept when it is alone, and the same file wants it resolved in a list |
| A script test about `2ch`, one about invalid registered values, and the font unit cycles | KNOWN-ISSUES KI-19, KI-22, KI-24 | A missing font, tests of an older specification, and rounding in fonts | **Left out** ([DECISIONS.md](../DECISIONS.md), "cssstyle is complete"): KI-19 wants a font that is not among the test fonts, KI-22 an older specification, and KI-24 fractions that a font does not keep |

## The script tests

[gaps/script-style.md](gaps/script-style.md) sorts the script tests of the style directories that fail into groups 432 to 456, each with its owner.

| | Before | Now |
|---|---|---|
| Failing tests of the style directories | 6,998 | 6,740 |
| Passing script tests, of 324,048 (Engine run) | 260,955 | 261,270 |
| Passing engine tests, of 35,268 | 33,033 | 33,045 |

"Before" is main without this package: c5fb2eeaa for the first row and 355b0d3bb for the others. 315 script tests and 13 engine tests were gained, and none was lost (Engine run 52468804862). `tests/wpt/baseline.tsv` has the 13. The expected results in `tests/wpt/script/` and the badge in the README still say 260,955: they are taken over from the run together with `tests/wpt/script-causes.tsv` when this is merged. The other checks of the run passed too: 18 plumbing programs, 29 feature tests, and the LayoutTests without a regression. The groups that `cssstyle` alone could fix (440 to 442, 445, 448, 450 and 453) have no failing test left. What remains needs the layout, the parser, the C interface, frames, or a test runner that loads the files of these pages; 43 tests are left out by decision (group 454).

The tests in the `parsing/` directories and in `cssom` are sorted by package `document-crates`, in `gaps/script-css-parsing.md`. Its group 421 is about computed values:

| Tests | Cause | Result |
|---|---|---|
| `mask-computed` (24 of 29) | The computed `mask` had every initial value in it | **Fixed**. Tests: `tests/computed.rs` |
| `line-height-computed` (4 of 7), `getComputedStyle-line-height` | A `line-height` without a unit was read as a number, and a percentage lost its fraction | **Fixed**, same file |
| `getComputedStyle-resolved-min-size-auto` (7) | `auto` where the minimum is zero | **Fixed**, same file |
| `webkit-box-computed` (8) | A `-webkit-box` with a line limit is a `flow-root` | **Fixed**, same file |
| `vertical-align-computed` (2 of 11) | `0` is `baseline` | **Fixed**, same file |
| `mask-computed` (5), `vertical-align-computed` (9), `white-space-shorthand-longhands` (8), `position-visibility-computed` (2) | The keywords are not in the grammar | Other owner: `cssparse` (`document-crates`) |
| `getComputedStyle-margins-roundtrip`, `-insets-absolute-roundtrip` (8) | `20.7px` is written `20.700001px`: every number of the engine becomes text in one function of `cssparse` | **Fixed** by package `document-crates` |
| `line-height-computed` (3) | Container units | Other owner: layout |

Groups 418 to 420 need the parser first.

## The engine tests

The reference tests compare two pictures. In "CSS cascade, values and syntax" 627 of 675 passed at the start, and 628 pass now; in "CSS selectors" 501 of 549, before and after. This is why each of the others fails. Except for those left out, the code that has to change is not `cssstyle`'s.

| Tests | Cause | Result |
|---|---|---|
| 19 of `css-values/calc-size/` | `calc-size()` | Other owner: layout ([group](gaps/css-calc-size.md)) |
| 6 of `css-conditional/at-supports-*` | `at-rule()` and namespaces in `@supports` | Other owner: `cssparse` (`document-crates`) |
| 22 of `css-pseudo/marker-*` | Properties of `::marker` | Other owner: `rendertree` and `boxlayout`. Style gives a marker every property it allows; the marker's box does not use them |
| 7 of `css-pseudo/slider/` | `::slider-*` | Other owner: `rendertree` |
| `css-shadow/has-slotted-*` (4), `part/exportparts-layered` | `:has-slotted` and `:host::part()` looked at the wrong nodes | **Fixed** in `domtree` (`SelectorChecker.cpp`) |
| `css-shadow/host-has-002` | `:host(:has(a b))` was dropped as invalid | **Fixed** in `cssparse` |
| `css-variables/` (3) | The name in `var()` can be any value | **Fixed** in `cssparse`, with `inherit()` as a value of its own |
| `container-queries/query-style-color` | A style query compared how colours are written, and a query for `::before` did not see the new style of its element | **Fixed**. Tests: `tests/conditional.rs`, `tests/pseudo_elements.rs` |
| `container-queries/inline-size-bfc-floats`, `multiple-conditions-001` | Container sizes | Other owner: layout |
| 12 of `css-pseudo/` about `::first-line`, `::first-letter` and the order of boxes | The boxes of these pseudo-elements | Other owner: `rendertree` and `boxlayout` |
| `spelling-error-001`, `grammar-error-001` | They need a spelling checker | **Left out**: Margen has none |
| `at-custom-media-basic` | Off by default | Other owner: `crate-settings` |
| `css-color/deprecated-sameas-002` | `ActiveCaption` is the text colour, as WebKit has it, and a check of the engine holds it there | Other owner: the engine's checks (`webkit/Source/Margen`) |
| `list-style-computed` (4), `animation-range-shorthand` (1), and `text-decoration` in `web-animations/` (7), of [group 20](gaps/css-serialization-details.md) | Computed shorthands with their initial values, `normal` after a named range, and `currentcolor` that an animation turned into a colour | **Fixed**. Tests: `tests/computed.rs` |
| `mask` in `web-animations/` (7), same group | The whole engine writes every value of a computed `mask` | Other owner: the engine's checks (`webkit/Source/Margen/g4_p5_plumbing.cpp`), which ask for the long text. The crate writes the short one |
| `filter: hue-rotate()` from `deg` to `rad` (1), same group | An interpolated angle is written with too many digits | Other owner: `cssparse`, which writes numbers as text |
| The rest: `ch` and `ic` units, scroll bars, SVG images | Fonts, layout and images | Other owner: `textshape`, `boxlayout`, `svgdom` |
