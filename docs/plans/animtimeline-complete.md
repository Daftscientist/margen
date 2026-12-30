<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
# animtimeline: what was open, and what happened to it

The first goal of Margen is that every step up to layout is finished, each as a crate that works on its own. This page is the list for [`animtimeline`](../../crates/animtimeline/README.md), which runs CSS animations, CSS transitions and the Web Animations API.

It has every limit that the crate's README, [STUBS.md](../STUBS.md) and [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) named when the work started (main at c5fb2eeaa, 2026-12-28), and the web-platform tests about animations that failed. Each line ends in one of these ways:

- **Fixed**: it works, and a test says so.
- **Left out**: decided, with the reason in [DECISIONS.md](../DECISIONS.md).
- **Other owner**: the code that has to change is in another crate or package, which is named.

"The composer" is `stylecompose`, which computes the styles of a document it drives. In every other document, `cssstyle` computes the style of one element when somebody reads it, and `animtimeline` adds the animations. That includes the documents that `boxlayout::TreeLayout` lays out: they have a render tree and no composer.

## Styles without the composer

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| Reading one element's style starts the transitions of that element and its ancestors only | STUBS "The Animations engine on the Window" | Style is worked out per element, so a change of the document counts when each element is read | **Fixed**: the first style read after a change is a style change event for the whole document (`tests/style_change_events.rs`) |
| A read of geometry does not count as a style change for `::before` and `::after` | STUBS "The Animations engine on the Window" | The same | **Fixed**: the event covers `::before`, `::after` and `::marker` (`tests/style_change_events.rs`) |
| Animated styles of `::selection`, `::placeholder`, `::backdrop` and the others have no test | README, STUBS "animtimeline (2026-12-18)" | They have no box, so only a read works them out | **Fixed** for `::first-line`, `::first-letter` and `::backdrop`, with tests (`tests/style_change_events.rs`). `::first-line` and `::first-letter` take `animation` and no `transition`, by their specification. `::selection` and the other highlights take no `transition` or `animation`, by their specification; `animate()` on them is tested. `::placeholder` is an ordinary element inside the control |
| A descendant of a transitioning element inherits the wrong value for its own `@starting-style` | STUBS "animtimeline (2026-12-21)" | The after-change style of elements without animations was not kept | **Fixed**: the event keeps the after-change style of the elements between (`tests/style_change_events.rs`) |
| SVG elements outside an `<svg>` root are not animated | STUBS "HTML parser and animation gaps" | Not looked for | **Fixed**, with a test (`tests/style_change_events.rs`) |
| Anchor-positioned elements are not deferred | STUBS "animtimeline (2026-12-18)" | Only the composer places a box at its anchor, so there is nothing to wait for | **Left out**: nothing is missing, because without the composer nothing is anchored |

## The Rust API

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| No timeline in `animate()` or on an `Animation` | STUBS "animtimeline (2026-12-21)" | Not offered; the web API of the `Window` has it | **Fixed**: `Timeline`, `AnimateOptions::timeline`, `Animation::set_timeline` (`tests/timelines.rs`) |
| No `rangeStart` and `rangeEnd` | STUBS "animtimeline (2026-12-21)" | The same | **Fixed**: `range_start` and `range_end` in the options and on the animation (`tests/timelines.rs`) |
| Text that is no range is ignored instead of refused | STUBS "The Animations engine on the Window" | WebKit's setters return nothing | **Fixed**: a `TypeError`, in Rust and in the web API (`tests/timelines.rs`) |
| Reading a range written with `calc()` | Found in the code | `TimelineRangeValue.cpp` reads a percentage that is not there | **Fixed** (`tests/timelines.rs`) |
| NaN is refused by each host, not by the engine | STUBS "animtimeline (2026-12-22)" | The engine's own check knows only infinity | **Fixed**: the engine's check refuses it for every host (`tests/timelines.rs`) |
| Nothing says when the next update is needed | README, STUBS "animtimeline (2026-12-18)" and "The Animations engine on the Window" | `needs_update` answers yes or no, also through a delay of an hour | **Fixed**: `next_update` (`tests/timelines.rs`) |
| Keyframes are a list, not the web's object of arrays | STUBS "animtimeline (2026-12-21)" | Rust has no such object; Python and Bun convert it | **Left out**: a list says the same, and Python and Bun convert the web's object |
| Promises, `onfinish` and `oncancel` | STUBS "animtimeline (2026-12-21)" and "The Animations engine on the Window" | The C interface has neither completions nor handler attributes | Other owner: the C interface ([BINDINGS.md](../BINDINGS.md#14-promise-returning-members)). In the crate `play_state()`, `pending()` and `EventRecorder` say the same |
| Times that are a percentage, `ViewTimeline.startOffset` and `endOffset` | STUBS "The Animations engine on the Window" | They are CSS Typed OM objects, which the C interface does not have | **Fixed**: `TimelineTime::Percent` and `Timeline::offsets` in the crate (`tests/timelines.rs`), and since 2026-12-30 the text of the percentage and numbers of pixels in every language (`crates/margen/tests/web_animations.rs`) |
| The settings cannot be changed from Rust | STUBS "animtimeline (2026-12-18)" | A document of the crates has fixed settings | Other owner: `crate-settings` |
| `ComputedEffectTiming.startTime` is not in the IDL | STUBS "HTML parser and animation gaps" | The member is commented out | **Left out**: a change of the public API in every language. It is always 0 |

## With boxes

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| A transform with percentages resolves against an empty box | README, STUBS "animtimeline (2026-12-18)" | Without a render tree there is no box | **Fixed** in the crate: it asks for the size of the box, which the program (`set_box`, tested in `tests/timelines.rs`) or the layout of a `TreeLayout` (tested in `tests/laid_out.rs`) gives. In a `Window` with `Layout` the layout of the window gives it (`crates/margen/tests/animations.rs`) |
| An animated transform does not move geometry | STUBS "The Animations engine on the Window" | The layout without a render tree does not apply transforms | **Fixed**: a `Window` with `Layout` lays out a render tree, which applies them (`window-treelayout`) |
| Scroll and view timelines are inactive | README, both STUBS sections | Nothing is a scroll container | **Fixed** in the crate: they follow the offsets given with `set_scroll_container` and `set_box` (tested in `tests/timelines.rs`), or else the boxes and sizes of the layout of a `TreeLayout`, in which nothing scrolls until the program says so (tested in `tests/laid_out.rs`). In a `Window` with `Layout` they are active and measure the boxes of its layout, where the scroll position is 0 (`crates/margen/tests/animations.rs`). Other owner for scrolling: `pagerun` |
| Animations on a compositing layer, and threaded animations | README, STUBS "animtimeline (2026-12-18)" | Nothing composites yet | **Left out** until a crate composites. No computed value depends on it |
| A view timeline whose subject is a `position: sticky` box that a layout placed | Found while testing with a layout | No layout query leaves the sticky offset out | Other owner: `rendertree` and `domtree`, which need such a query. A box given with `set_box` is right |
| The computed style of a `::before` or `::after` with a box is that of the last layout | Found while testing with a layout | `Element::computedStyle` reads the style of its box | Other owner: `domtree` |

The last thing that was open here, a `Window` whose layout gives these figures, came with `window-treelayout`. `crates/margen/tests/animations.rs` tests transforms in percent and scroll and view timelines there.

## The engine tests

These run in the whole engine and compare pictures or computed values.

| Tests | Cause | Result |
|---|---|---|
| Properties and values the engine did not support | `column-height`, `text-spacing-trim` | **Fixed** on 2026-12-22, by groups 28 and 92 of the [gap list](conformance-gaps.md) |
| Images animated before they load (12) | `crossfadeBlend` in `cssstyle` | **Fixed** on 2026-12-22, by group 38 |
| `text-decoration` shorthand, `hue-rotate()` in `filter` | How `cssstyle` writes values as text | Other owner: `cssstyle` |
| `css-animations/keyframes-tree-scoped-property-with-var` | Anchor positioning | Other owner: layout |
| Left-out tests: promises, events, frames, comparison helpers, reftests with script | The engine job has no script engine | **Fixed** on 2026-12-24 for all but the reftests: the pages run as written under Bun. The reftests with script stay out: [excluded.tsv](../../tests/reftests/excluded.tsv) has the reason |
| `margen_wpt` does not step the page's clock | It sets `currentTime`, as the pages do | **Left out** ([DECISIONS.md](../DECISIONS.md), "the WPT runner sets the current time"). The script tests step the clock |
| The reader of animation cases has an interpreter of its own | `jsliteral.py` cannot read negative numbers or template strings | Other owner: the test tools. It limits no program |
| `scroll-timeline-on-pseudo-002` | The scroll container is a pseudo-element, and a timeline's source can only be an element | **Left out**: WebKit 2.54.3 fails it too. WebKit fixed it in December 2026 (its commit 487c48bdc8) |
| `view-timeline-pseudo-on-scroller-002` | A timeline gets its time after the first layout, in the step of a rendering update that the engine's `Page` does not have | **Fixed** on 2026-12-30: the engine (`webkit/Source/Margen/Engine.cpp`) asks the timelines again after a layout |
| `animation-trigger-fill-mode-none` | `animation-trigger` is not in WebKit 2.54.3 | **Left out** |
| `parsing/animation-range-shorthand`, `entry normal` | The shorthand is written as `entry` | Other owner: `cssparse` ([group 20](conformance-gaps.md)). WebKit fails it too |
| `css-image-animation/image-animation-pseudo-animated-image` | Animated pictures, which are not animations of a style | Other owner: painting |
| `css-view-transitions/animation-name-ua-prefix` | The keyframes that view transitions bring along | Other owner: view transitions |
| `motion/offset-path-url-003` and `-004` | Rounding along a circle ([css-motion-path.md](gaps/css-motion-path.md)) | **Left out**: WebKit fails them too |
| `mask` with a `url()` (7 cases) | The shorthand is written with all its parts, where the test wants the shortest form | Other owner: `cssstyle`. WebKit fails them too |
| 3 pages of `svg/animations` | SVG's own animations (`<animate>`) | **Left out**: they stay off ([DECISIONS.md](../DECISIONS.md), "SMIL stays off") |

## The script tests

[gaps/script-animations.md](gaps/script-animations.md) sorts the failing script tests of the animation areas into groups 380 to 395. At the start 7,565 failed. `main` has 7,561 before this package is merged, and 7,525 with it. The groups in which the engine gave the answer:

| Group | At the start | At the end | What is left, and whose it is |
|---|---|---|---|
| 390 | 15 | 14 | When transitions start. WebKit 2.54.3 answers the same or the page is newer: **left out**. Container sizes, font widths and `position-try`: other owner, `window-treelayout` |
| 391 | 19 | 9 | Pseudo-elements. `getAnimations({ pseudoElement })`, and `pseudoElement` of an effect without a target, are not in WebKit 2.54.3: **left out** |
| 392 | 14 | 14 | `calc()` as an offset, and values that the newer specification does not clamp. WebKit 2.54.3 does neither: **left out** |
| 393 | 9 | 9 | Frames, `showModal()` and the load event, which a `Window` does not have: **left out** |
| 394 | 32 | 23 | Single tests. WebKit 2.54.3 fails them or does not have the page: **left out**. Frames and the clock of the test layer: other owner, the test tools |
| 385 | 54 | 37 | Scroll and view timelines. Most need a `Window` that scrolls: other owner, `pagerun`. `window-treelayout` brought the boxes |

In the whole run 262,078 of 324,050 script tests pass, where `main` has 262,041 of 324,048: 37 more, and none that passed fails (engine run of 2026-12-29, commit a70a19588).

The decision to leave out what WebKit 2.54.3 does otherwise is in [DECISIONS.md](../DECISIONS.md), "animtimeline: what it reads, and what it leaves to others".
