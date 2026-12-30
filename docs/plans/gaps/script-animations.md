# Script tests of animations: why the rest fail

Groups 380 to 395 of the [conformance gap list](../conformance-gaps.md#script-tests-of-animations). Opened by the package `window-animations` on 2026-12-24; counted again and corrected by `animtimeline-complete` on 2026-12-29.

Before that package a `Window` ran no animations, and 46,241 [script tests](../../TESTING.md#running-a-page-under-bun) failed for it. Now the pages run on the engines `Style`, `Layout` and `Animations`, with a clock that the test layer moves as a browser's frames would. This page sorts what is left: every failure on a page about animations where the engine gave another answer than the test wants, and every other failure that the run puts down to animations.

## The groups

"Days left" is a guess at the work to finish the group; "-" means that there is nothing to do here.

<!-- script-groups:begin -->
| Group | What | Whose | Tests failing | Days left |
|---|---|---|---|---|
| [380](#380) | `calc-size()` and `interpolate-size` | not in WebKit 2.54.3 | 2,841 | - |
| [381](#381) | Rules in the gaps of a grid or a flex container | not in WebKit 2.54.3 | 0 | - |
| [382](#382) | Other properties and values that WebKit does not read | not in WebKit 2.54.3 | 1,757 | - |
| [383](#383) | Animation triggers and newer parts of scroll-driven animations | not in WebKit 2.54.3 | 590 | - |
| [395](#395) | Properties that WebKit reads only with a setting on | switched off in WebKit | 154 | - |
| [384](#384) | WebKit animates the value in another way than the test asks | not in WebKit 2.54.3 | 984 | - |
| [385](#385) | Scroll and view timelines: nothing scrolls in a window | layout | 37 | - |
| [386](#386) | Values that `getComputedStyle()` takes from the layout | layout | 793 | - |
| [387](#387) | The `Layout` engine cannot lay the page out | layout | 61 | - |
| [388](#388) | SVG's own animations (`<animate>`, `<set>`) | C interface | 219 | 3 |
| [389](#389) | CSS Typed OM: times, offsets and values as objects | C interface | 20 | - |
| [390](#390) | When a style change starts, cancels or keeps a transition | not in WebKit 2.54.3 | 14 | - |
| [391](#391) | Animations of pseudo-elements | not in WebKit 2.54.3 | 9 | - |
| [392](#392) | Keyframes: offsets that are calculated, and clamping | not in WebKit 2.54.3 | 14 | - |
| [393](#393) | `<dialog>`, frames, the load event, simulated clicks | left out on purpose | 9 | - |
| [394](#394) | Single defects | not in WebKit 2.54.3 | 23 | - |
| | **All** | | **7,525** | |
<!-- script-groups:end -->

"Whose" says who can make the tests pass:

- **engine**: WebKit's C++ in the crates, or how `animtimeline` drives it without a render tree.
- **C interface**: the engine has it and `libmargen` has no function for it.
- **layout**: needs scrolling, or values that come from an element's box.
- **left out on purpose**: [ARCHITECTURE.md](../../ARCHITECTURE.md) or [STUBS.md](../../STUBS.md) says that Margen does not do it.
- **switched off in WebKit**: WebKit reads the property only with a setting on, as in its own test runs, and what it does with it is not finished.
- **not in WebKit 2.54.3**: WebKit does not have the feature, or does it in another way.

How the causes were checked: for the 70 pages with the most failures, by comparing each failing test with WebKit's own expected result at the same revision (`LayoutTests/imported/w3c/web-platform-tests/`, the `-expected.txt` file next to each page). Where WebKit fails the test too, the cause is WebKit's. Where it passes, the cause was looked up in the code. For the other pages, by reading the test and its message.

A failure is assigned by its page, its name and its message, with the rules in [`animation_groups.py`](../../../scripts/verify/wpt-bun/animation_groups.py). A new failure on a known page lands in that page's group, so read it before you believe the group. To count again, take `wpt/bun-pages.jsonl` from the artifact `script-test-results` of an [engine run](../../../.github/workflows/engine.yml):

```sh
python3 scripts/verify/wpt-bun/script-groups.py RESULT/wpt/bun-pages.jsonl --area animations             # the table
python3 scripts/verify/wpt-bun/script-groups.py RESULT/wpt/bun-pages.jsonl --area animations --list 390  # the tests of a group
```

## Not in WebKit 2.54.3

Each test of these pages checks one property at one moment of an animation, in up to five ways (transition, CSS animation, Web Animations and two more). So one missing value makes hundreds of tests fail.

### 380

**`calc-size()` and `interpolate-size`.** WebKit does not have the function or the property ([group 219](css-calc-size.md)). The pages also check that a size keyword such as `min-content` animates, which needs both.

### 381

**Rules in the gaps of a grid or a flex container** (`css/css-gaps`): the longhands of `row-rule` and `rule`, lists and `repeat()` in `column-rule`, and the insets. **Done:** the package `gap-decorations` built the module ([group 171](css-gap-decorations.md)), and none of the tests that were here fails any more.

### 382

**Other properties and values that WebKit does not read.** The test stops at "'from' value should be supported". The largest: `path()` and `shape()` in `shape-outside`, a `polygon()` with rounded corners, `text-size-adjust` under its standard name, `columns` with a height, `stretch()` as a function, `border-shape`, `overlay` and `forced-color-adjust`.

### 383

**Animation triggers and newer parts of scroll-driven animations**: `animation-trigger`, `timeline-trigger` and its longhands, `TimelineTrigger`, and `ident()` in the name of a timeline.

### 384

**WebKit animates the value in another way than the test asks.** WebKit gives the same answers in its own runs.

- Pictures (`background-image`, `border-image-source`, `list-style-image`, `mask-border-source`): WebKit fades from one to the other with `cross-fade()`. The specification says to switch half way.
- `text-underline-offset` and `text-decoration-thickness`: a percentage computes to pixels, so the middle of an animation is in pixels too.
- `backdrop-filter` that adds to a filter with `url()`, `transform` between matrices that have to be taken apart, the sign of an axis and an angle in `rotate`, and a rounding of `outline-offset`.
- `vertical-align` between a keyword and a length, `font-palette` between palettes, `hyphenate-limit-*` and `text-decoration-inset: auto`: WebKit switches, or mixes, where the test wants the other.
- `aspect-ratio` in vertical writing modes: a defect that has a fix ([STUBS.md](../../STUBS.md#the-animations-engine-on-the-window-2026-12-24)).
- `random()`: a new number for each element and keyframe, which the page does not expect.

### 395

**Properties that WebKit reads only with a setting on**: `object-view-box`, `baseline-source` and `dynamic-range-limit`. Margen turns such a setting on when the parser and the computed value are finished ([DECISIONS.md](../../DECISIONS.md#2026-12-22-css-feature-flags-and-flow-start-as-the-computed-form-of-flex-start-gap-css-a)), and leaves these three off.

## Layout

### 385

**Scroll and view timelines.** Nothing in a window scrolls ([STUBS.md](../../STUBS.md#the-layout-engine-on-the-window-2026-12-22)), so an animation on one of these timelines stays where the scroll position 0 puts it. Their source, their axis and their ranges are right since `animtimeline-complete` (2026-12-29), and in the crate they run on the positions that a program gives ([the crate's README](../../../crates/animtimeline/README.md)). The sizes and boxes are those of the window's layout since `window-treelayout`; the scrolling comes with `pagerun`. A few of the tests ask for something else: a keyframe at a place of a timeline (`entry 0%`), which the C interface has no type for, and `body` as a scroll container of its own in quirks mode, which the DOM only finds with a render tree.

### 386

**Values that `getComputedStyle()` takes from the layout.** In a browser the used value of `transform` is a matrix, `transform-origin` and `perspective-origin` are in pixels, and so is a `width` in percent. A window gives the computed value: `translateX(20px)`, `50% 50%`, `40%`. The animations themselves are right.

### 387

**The `Layout` engine cannot lay the page out.** The tests read `offsetTop` or `offsetWidth`, some only to bring the styles up to date, in a document with a box that a `Window` does not lay out yet: flex, grid, columns, table captions, a shadow tree. Every geometry member of such a document fails with the name of the box. (`boxlayout` can lay most of them out from a render tree, which a `Window` does not have yet.)

## The C interface

### 388

**SVG's own animations** (`<animate>`, `<set>`, `<animateMotion>`). They have a clock of their own, which `advance()` does not move, and `libmargen` has no `pauseAnimations()`, `setCurrentTime()` or `beginElement()`. Almost every page calls one of them first.

### 389

**CSS Typed OM.** `CSS.percent()`, `CSSNumericValue` and `computedStyleMap()`: objects that have no form in C. On a scroll timeline, times are such objects.

## The engine

### 390

**When a style change starts, cancels or keeps a transition.** Since `animtimeline-complete` the first style that is read after a change counts for the whole document, as in a browser. What is left:

- `after-change-style-inherited`: an element whose parent is in a transition should inherit the parent's new style at once. WebKit does not do that and fails the tests too;
- `vertical-align` between a keyword and a length, which WebKit fails too;
- `revert-layer` inside `@starting-style`: a page that is newer than WebKit 2.54.3;
- a container query of a size inside `@starting-style`, a width that a font decides, a `width` in the units of the parent, and `position-try`: they need the layout.

### 391

**Animations of pseudo-elements.** The style change events cover pseudo-elements since `animtimeline-complete`. What is left is not in WebKit 2.54.3: `getAnimations({ pseudoElement })`, and `effect.pseudoElement` of an effect that has no target, which WebKit answers with null.

### 392

**Keyframes: offsets that are calculated, and clamping.** `calc(0.5)` as an offset, and `opacity` between numbers outside 0 to 1, which the newest text of the specification no longer clamps. WebKit 2.54.3 refuses the first, as its own expected results say. It clamps the second, and the pages that ask for that are newer than it.

### 394

**Single defects.** Read them with `--list 394`. No cause is in `animtimeline`:

- WebKit fails them too: the order of cancel events (`event-dispatch`), logical shorthands of different lengths, and a registered property that refers to another animated one.
- Pages that are newer than WebKit 2.54.3: `text-decoration-inset`, and two style sheets with the same `@keyframes` text (`keyframes-rule-caching`).
- The test layer: it starts an animation in a step of its own before the frame, so a function of `requestAnimationFrame` that a `ready` promise asks for runs one frame later than in a browser, and its clock starts at 0, so the start time of the first animation is 0 (`update-and-send-events`, `startTime`).

## Left out on purpose

### 393

**`<dialog>`, frames, the load event, simulated clicks.** `showModal()` is not in the C interface, a window has no frames, and it has no load event to run a script before.

## What passed before and does not now

Some tests passed only because nothing moved: the start or the end of an animation was also what the element showed without one. With animations they get WebKit's real answer, which is another one. They are [KI-70](../../KNOWN-ISSUES.md). [KI-71](../../KNOWN-ISSUES.md) are those that changed because the pages can read positions and sizes now.
