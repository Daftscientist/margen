<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
# animtimeline: what was open, and what happened to it

The first goal of Margen is that every step up to layout is finished, each as a crate that works on its own. This page is the list for [`animtimeline`](../../crates/animtimeline/README.md), which runs CSS animations, CSS transitions and the Web Animations API.

It has every limit that the crate's README, [STUBS.md](../STUBS.md) and [KNOWN-ISSUES.md](../KNOWN-ISSUES.md) named when the work started (main at c5fb2eeaa, 2026-12-28), and the web-platform tests about animations that failed. Each line ends in one of these ways:

- **Fixed**: it works, and a test says so.
- **Left out**: decided, with the reason in [DECISIONS.md](../DECISIONS.md).
- **Other owner**: the code that has to change is in another crate or package, which is named.
- **Open**: not done yet. No line may end this way.

"The composer" is `stylecompose`, which computes the styles of a document that has a render tree. Without a render tree, `cssstyle` computes the style of one element when somebody reads it, and `animtimeline` adds the animations.

## Styles without a render tree

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| Reading one element's style starts the transitions of that element and its ancestors only | STUBS "The Animations engine on the Window" | Style is worked out per element, so a change of the document counts when each element is read | Open |
| A read of geometry does not count as a style change for `::before` and `::after` | STUBS "The Animations engine on the Window" | The same | Open |
| Animated styles of `::selection`, `::placeholder`, `::backdrop` and the others have no test | README, STUBS "animtimeline (2026-12-18)" | They have no box, so only a read works them out | Open |
| A descendant of a transitioning element inherits the wrong value for its own `@starting-style` | STUBS "animtimeline (2026-12-21)" | The after-change style of elements without animations was not kept | Open |
| SVG elements outside an `<svg>` root are not animated | STUBS "HTML parser and animation gaps" | Not looked for | Open |
| Anchor-positioned elements are not deferred | STUBS "animtimeline (2026-12-18)" | Without a render tree there are no anchors, so there is nothing to wait for | Open |

## The Rust API

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| No timeline in `animate()` or on an `Animation` | STUBS "animtimeline (2026-12-21)" | Not offered; the web API of the `Window` has it | Open |
| No `rangeStart` and `rangeEnd` | STUBS "animtimeline (2026-12-21)" | The same | Open |
| Text that is no range is ignored instead of refused | STUBS "The Animations engine on the Window" | WebKit's setters return nothing | Open |
| Reading a range written with `calc()` | Found in the code | `TimelineRangeValue.cpp` reads a percentage that is not there | Open |
| NaN is refused by each host, not by the engine | STUBS "animtimeline (2026-12-22)" | The engine's own check knows only infinity | Open |
| Nothing says when the next update is needed | README, STUBS "animtimeline (2026-12-18)" and "The Animations engine on the Window" | `needs_update` answers yes or no, also through a delay of an hour | Open |
| Keyframes are a list, not the web's object of arrays | STUBS "animtimeline (2026-12-21)" | Rust has no such object; Python and Bun convert it | Open |
| Promises, `onfinish` and `oncancel` | STUBS "animtimeline (2026-12-21)" and "The Animations engine on the Window" | The C interface has neither completions nor handler attributes | Other owner: the C interface ([BINDINGS.md](../BINDINGS.md#14-promise-returning-members)). In the crate `play_state()`, `pending()` and `EventRecorder` say the same |
| Times that are a percentage, `ViewTimeline.startOffset` and `endOffset` | STUBS "The Animations engine on the Window" | They are CSS Typed OM objects, which the C interface does not have | Open for the crate. Other owner for the `Window`: the C interface |
| The settings cannot be changed from Rust | STUBS "animtimeline (2026-12-18)" | A document of the crates has fixed settings | Other owner: `crate-settings` |
| `ComputedEffectTiming.startTime` is not in the IDL | STUBS "HTML parser and animation gaps" | The member is commented out | Open |

## With boxes

| Limit | Where it was named | Cause | Result |
|---|---|---|---|
| A transform with percentages resolves against an empty box | README, STUBS "animtimeline (2026-12-18)" | Without a render tree there is no box | Open; needs `window-treelayout` |
| An animated transform does not move geometry | STUBS "The Animations engine on the Window" | The layout without a render tree does not apply transforms | Open; needs `window-treelayout` |
| Scroll and view timelines are inactive | README, both STUBS sections | Nothing is a scroll container | Open; needs `window-treelayout` |
| Animations on a compositing layer, and threaded animations | README, STUBS "animtimeline (2026-12-18)" | Nothing composites yet | Open |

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
| The other rows of [baseline.tsv](../../tests/wpt/baseline.tsv) | Sorted below | Open |

## The script tests

[gaps/script-animations.md](gaps/script-animations.md) sorts the failing script tests of the animation areas into groups 380 to 395. At the start 7,565 failed. The groups in which the engine gave the answer:

| Group | At the start | Cause |
|---|---|---|
| 390 | 15 | Transitions with pseudo-elements, `@starting-style` and container queries |
| 391 | 19 | Animations of pseudo-elements, and `getAnimations({ pseudoElement })` |
| 392 | 14 | Values of an animated property that the newer specification clamps |
| 393 | 9 | Sorted below |
| 394 | 32 | Keyframes read back, events, ranges, custom properties |
| 385 | 54 | Scroll and view timelines that do not need a scroll position |
