<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
# Script tests of style: what is left

Groups 430 to 459 of the [conformance gap list](../conformance-gaps.md). Opened by the package `cssstyle-complete` on 2026-12-28.

The [script tests](../../TESTING.md#running-a-page-under-bun) of the directories about style: `css-variables`, `css-cascade`, `css-values`, `css-env`, `css-mixins`, `css-properties-values-api`, `css-pseudo`, `css-conditional`, `css-color`, `css-color-hdr`, `css-color-adjust`, `css-ui`, `css-nesting`, `css-shadow`, `css-content`, `css-logical`, `selectors` and `mediaqueries`. The CSSOM and every `parsing/` directory have their own page (groups 410 to 424). Each failing test is in one group. "Whose" is the crate or package that has the code to change.

## The groups

<!-- script-style-groups:begin -->
| Group | What | Whose | Tests failing |
|---|---|---|---|
| [430](#430) | Calls that the C interface does not have: `matchMedia()`, `computedStyleMap()`, `pseudo()`, `@property` rules | C interface | 980 |
| [431](#431) | Container size queries and container units | layout | 514 |
| [432](#432) | `calc-size()` and `interpolate-size` | layout ([group](css-calc-size.md)) | 3,090 |
| [433](#433) | Values and sizes that come from the layout | layout | 334 |
| [434](#434) | Files that a page loads: `<link>`, `@import`, fonts, frames | `loader-2` | 374 |
| [435](#435) | The pointer, the keyboard, focus, dialogs, canvas and other parts of a page | `pagerun` | 327 |
| [436](#436) | Properties, values and selectors that the parser does not have | `cssparse` | 225 |
| [437](#437) | Features that are off by default | `crate-settings` | 193 |
| [438](#438) | Animations: interpolation and keyframes | `animtimeline` | 55 |
| [439](#439) | How a value is written | `cssparse` | 56 |
| [440](#440) | Properties that apply to `::first-line` and `::first-letter` | `cssstyle` | 91 |
| [441](#441) | Highlight pseudo-elements inherit from the parent's highlight | `cssstyle` | 29 |
| [442](#442) | `@scope`: implicit, nested and visited scoping roots | `cssstyle` | 19 |
| [443](#443) | `var()`, `env()` and `attr()`: a name from a substitution, a fallback in braces | `cssstyle` and `cssparse` | 83 |
| [444](#444) | `inherit()` and `ident()` | `cssstyle` and `cssparse` | 74 |
| [445](#445) | Custom functions: units, typed parameters | `cssstyle` | 66 |
| [446](#446) | `AccentColor` follows `accent-color`; system colours | `cssstyle` | 43 |
| [447](#447) | An empty custom property is written as a space | `cssstyle` and `cssparse` | 20 |
| [448](#448) | Font-relative units in font properties and style queries | `cssstyle` | 75 |
| [449](#449) | `random()` and `random-item()` | `cssstyle` and `cssparse` | 239 |
| [450](#450) | Registered custom properties | `cssstyle` | 23 |
| [451](#451) | Layers in adopted sheets | `cssstyle` | 2 |
| [452](#452) | `:has-slotted()`, `:host` and shadow trees | `cssstyle` | 29 |
| [453](#453) | Single differences in computed values | `cssstyle` | 57 |
| | **All** | | **6,998** |
<!-- script-style-groups:end -->

The table is made by [script-style-groups.py](script-style-groups.py) from the results of the engine workflow (artifact `script-test-results`). Run it again with a newer result and `--write`; it fails when a failure is in no group. `--list 443` prints the tests of a group. The groups were sorted by page and message; where a cause below was not found by reading the code, it says so.

### 430

**Calls that the C interface does not have.** The engine has them, and the [C interface](../../BINDINGS.md) that the script tests go through does not: `window.matchMedia()`, `computedStyleMap()` and `attributeStyleMap`, `element.pseudo()`, the members of an `@property` rule, and the `-webkit-` names of declarations.

### 431

**Container size queries and container units.** They need the size of a laid-out box, and style is resolved here without one.

### 432

**`calc-size()` and `interpolate-size`.** See the [group on calc-size](css-calc-size.md).

### 433

**Values that come from the layout.** A percentage in `width`, the matrix of a `transform` and the size of a marker are used values: `getComputedStyle()` gives them for an element that has a box. The pages of these tests get the computed value.

### 434

**Files that a page loads.** A page under Bun loads no style sheet, font or frame.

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

**Properties of `::first-line` and `::first-letter`.** `getComputedStyle()` gives every property that the page set, and only some apply to these pseudo-elements.

### 441

**Highlights.** `::selection`, `::highlight()` and the others inherit from the same highlight of the parent element.

### 442

**`@scope`.** An implicit `@scope` in a constructed sheet has no owner element, so its rules never match.

### 443

**Substitution functions.** The name in `var()` can come from another function, and a fallback in `{}` stands for what is inside the braces.

### 444

**`inherit()` and `ident()`.** Two functions of CSS Values 5.

### 445

**Custom functions.** A font-relative unit in a typed parameter of `@function` computes to 0, and a parameter's type does not reach the nested calls.

### 446

**`AccentColor`.** The keyword gives the platform's colour, and the tests want the element's `accent-color`. The other system colours of the group come from the Adwaita theme.

### 447

**An empty custom property.** `--x:;` is written as one space, so that it differs from a property that is not there.

### 448

**Font-relative units** in the properties of the font itself and in style queries.

### 449

**`random()` and `random-item()`.**

### 450

**Registered custom properties.**

### 451

**Layers in adopted sheets.**

### 452

**Shadow trees and selectors.** Matching and restyling of `:has-slotted()` and `:host`, and the edges of `.foo-*` and `:lang()`.

### 453

**Single tests**, each with a cause of its own.
