<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
# Script tests of style: what is left

Groups 432 to 459 of the [conformance gap list](../conformance-gaps.md). Opened by the package `cssstyle-complete` on 2026-12-28.

The [script tests](../../TESTING.md#running-a-page-under-bun) of the directories about style: `css-variables`, `css-cascade`, `css-values`, `css-env`, `css-mixins`, `css-properties-values-api`, `css-pseudo`, `css-conditional`, `css-color`, `css-color-hdr`, `css-color-adjust`, `css-ui`, `css-nesting`, `css-shadow`, `css-content`, `css-logical`, `selectors` and `mediaqueries`. The CSSOM and every `parsing/` directory have their own page (groups 410 to 424). Each failing test is in one group. "Whose" is the crate or package that has the code to change.

## The groups

<!-- script-style-groups:begin -->
| Group | What | Whose | Tests failing |
|---|---|---|---|
| [455](#455) | Calls that the C interface does not have: `matchMedia()`, `computedStyleMap()`, `pseudo()`, `@property` rules | `margen-bindgen` | 1,013 |
| [456](#456) | Container size queries and container units | layout | 519 |
| [432](#432) | `calc-size()` and `interpolate-size` | layout ([group](css-calc-size.md)) | 3,090 |
| [433](#433) | Values and sizes that come from the layout | layout | 352 |
| [434](#434) | Frames, and pages that need the `Load` engine | `navigate`; the test runner | 393 |
| [435](#435) | The pointer, the keyboard, focus, dialogs, canvas and other parts of a page | `pagerun` | 330 |
| [436](#436) | Properties, values and selectors that the parser does not have | `cssparse` | 279 |
| [437](#437) | Features that are off by default | `crate-settings` | 193 |
| [438](#438) | Animations: interpolation and keyframes | `animtimeline` | 66 |
| [439](#439) | How a value is written | `cssparse` | 63 |
| [440](#440) | Properties that apply to `::first-line` and `::first-letter` | `cssstyle` | 0 |
| [441](#441) | Highlight pseudo-elements inherit from the parent's highlight | `cssstyle` | 0 |
| [442](#442) | `@scope`: implicit, nested and visited scoping roots | `cssstyle` | 0 |
| [443](#443) | `var()`, `env()` and `attr()`: a name from a substitution, a fallback in braces | `cssparse` | 65 |
| [444](#444) | `inherit()` and `ident()` | `cssparse` | 71 |
| [445](#445) | Custom functions: units, typed parameters | `cssstyle` | 0 |
| [446](#446) | System colours that the form controls do not have | `domtree` (`html.css`) | 12 |
| [447](#447) | An empty custom property is written as a space | `cssparse` | 11 |
| [448](#448) | Font-relative units in font properties and style queries | `cssstyle` | 0 |
| [449](#449) | `random()` in custom properties, its keys, and `random-item()` | `cssparse` and `crate-settings` | 237 |
| [450](#450) | Registered custom properties | `cssstyle` | 0 |
| [452](#452) | `:has-slotted` looks at the nodes of a slot, not at the flattened ones | `domtree` | 3 |
| [453](#453) | Single differences in computed values | `cssstyle` | 0 |
| [454](#454) | Tests that expect something else than the specification or Margen's decisions | left out | 43 |
| | **All** | | **6,740** |
<!-- script-style-groups:end -->

6,998 tests failed at the start, on main at c5fb2eeaa, and 6,740 now, on main at 355b0d3bb with this package. The groups that were `cssstyle`'s are at 0.

The package that finishes `cssparse` and `domtree` is `document-crates`, and the one for layout comes after `window-treelayout`. `margen-bindgen` makes the C interface and the calls of the five languages from it.

The table is made by [script-style-groups.py](script-style-groups.py) from the results of the engine workflow (artifact `script-test-results`). Run it again with a newer result and `--write`; it fails when a failure is in no group. `--list 443` prints the tests of a group. The groups were sorted by page and message; where a cause below was not found by reading the code, it says so.

### 455

**Calls that the C interface does not have.** The engine has them, and the [C interface](../../BINDINGS.md) that the script tests go through does not: `window.matchMedia()`, `computedStyleMap()` and `attributeStyleMap`, `element.pseudo()`, the members of an `@property` rule, and the `-webkit-` names of declarations.

### 456

**Container size queries and container units.** They need the size of a laid-out box, and style is resolved here without one.

### 432

**`calc-size()` and `interpolate-size`.** See the [group on calc-size](css-calc-size.md).

### 433

**Values that come from the layout.** A percentage in `width`, the matrix of a `transform` and the size of a marker are used values: `getComputedStyle()` gives them for an element that has a box. The pages of these tests get the computed value.

### 434

**Frames and files.** 219 of these tests are on pages with an `<iframe>`, for which nothing is loaded yet: package `navigate`. Most of the other 174 need a style sheet, a font or an image. A `Window` with the `Load` engine loads those since 2026-12-29, but the test runner gives that engine only to the pages in the list `LOADING` of [`run.py`](../../../scripts/verify/wpt-bun/run.py), and the style directories are not in it. A few need `FontFace`, `DOMParser` or custom elements.

### 435

**The page around the document.** The pointer and the keyboard, focus that needs a layout, modal dialogs, fullscreen, media playback, canvas.

### 436

**What the parser does not have.** `dynamic-range-limit`, `forced-color-adjust`, `caret-shape`, `nav-*`, `at-rule()` in `@supports`, and pseudo-elements after `::part()`.

### 437

**Off by default.** `@mixin`, `@private` and `@custom-media`. Which features are on is one list for all crates.

### 438

**Animations.** Interpolation and keyframes, which `animtimeline` runs.

### 439

**How a value is written.** Mostly math functions that the tests expect in a simpler form.

### 440

**Properties of `::first-line` and `::first-letter`.** Fixed: only the properties that the specification lists for them apply.

### 441

**Highlights.** Fixed: `::selection`, `::highlight()` and the others inherit from the same highlight of the parent element, and `currentcolor` in one is the colour of the element.

### 442

**`@scope`.** Fixed: an implicit `@scope`, nested scopes, and visited links as roots and limits. The tests with a constructed sheet are in [455](#455).

### 443

**Substitution functions.** The name in `var()` can come from another function, and a fallback in `{}` stands for what is inside the braces. `cssstyle` replaces both; the parser rejects them first.

### 444

**`inherit()` and `ident()`.** Two functions of CSS Values 5. The parser does not have them. `cssstyle` can replace `inherit()` when it does.

### 445

**Custom functions.** Fixed: units, typed parameters, and the types of the functions that call each other.

### 446

**System colours of form controls.** `AccentColor` is fixed: it is the element's `accent-color`. What is left compares `Field` and `ButtonFace` with the colours that a text field and a colour picker have. Those come from the user agent's style sheet, `html.css`, which `domtree` holds: it gives a text field `Canvas`, and the picker no colours of its own. The last test wants `Highlight` to be another colour on a dark page. A check of the whole engine (`webkit/Source/Margen/g4_p7_theme.cpp`) holds that it is the same one, so the two have to change together.

### 447

**An empty custom property.** `--x:;` is written as one space, so that it differs from a property that is not there. `getComputedStyle()` does so; a declaration block is the parser's.

### 448

**Font-relative units** in the properties of the font itself, on the root element and in style queries. Fixed. Three pages also need a font file, and are in [434](#434).

### 449

**`random()` and `random-item()`.** `random()` works in the properties of CSS. In a custom property the parser refuses it, because it does not keep the name that a random number is shared by. The keywords that say who shares a number (`property-scoped`, `property-index-scoped`) are of a newer draft than the parser's. `random-item()` is off by default, and the list of features is one for all crates.

### 450

**Registered custom properties.** Fixed: units, cycles, and values that depend on the element.

### 452

**`:has-slotted`.** It looks at the nodes assigned to a slot. The specification means the flattened ones, so a slot that holds only an empty slot does not match. The matching is in `domtree` (`SelectorChecker.cpp`).

### 453

**Single tests**, each with a cause of its own. Fixed.

### 454

**Left out.** The tests expect something else than the current specification, or than a decision of Margen: default values of SVG 1.1, `@property` in a shadow tree, `sibling-index()` in a rule from outside, `:has-slotted()` with a selector, exact fractions in the properties of a font, and `currentcolor` in an inherited `color-mix()`. The reasons are in [DECISIONS.md](../../DECISIONS.md) (2026-12-28, "cssstyle is complete").
