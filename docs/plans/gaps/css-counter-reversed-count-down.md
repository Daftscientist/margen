# Reversed counters count down: counter-reset: reversed(name) without an integer

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-counter-reversed`. Opened 2026-12-22 by the package that finished [counter-reset: reversed() counters](css-counter-reversed.md): the parsing is done there, the count-down is here.

| | |
|---|---|
| Tests in this group | 62 (62 WPT reftests); the list is [tests/css-counter-reversed-count-down.txt](tests/css-counter-reversed-count-down.txt) |
| First goal (stage) | layout |
| Crates | `rendertree` |
| Effort estimate | 3 days |
| Status | done for 56 of 62 (2026-12-22); the other 6 are named below |
| How sure the cause is | checked (tests, render trees and engine code read) |

### Cause

A reversed counter without an integer (`counter-reset: reversed(name)`, and the `list-item` counter of `<ol reversed>` without `start`) must start at a value that [CSS Lists 3](https://drafts.csswg.org/css-lists/#instantiating-counters) calculates from its scope: the sum of the negated increments of the elements that increment or set the counter, plus the last increment that is not zero. The counter tree (`CounterNode`, `RenderCounter`) took the starting value from the style, which is 0 for such a counter, and `RenderListItem` had its own copy of the list numbering that knew only `<ol reversed>`.

### Result

56 of the 62 reftests pass (the first 50 are `counter-reset-reversed-*`, `foo-counter-reversed-*` and `li-value-reversed-*`; the other six are `li-list-item-counter-002` to `005`, `counter-list-item-2` and the CSS 2 test `counter-reset-increment-002`, which the same change fixes). The engine job counts 14,973 of 16,112 WPT cases passing after the change; 56 of its cases are new passes of this change. No WPT regression, and one LayoutTests change, below.

What was built, all in `crates/rendertree/native/Source/WebCore/rendering/`:

- `RenderCounter.cpp`: `planCounter` returns the whole plan of a counter on an element (reset, increment, set, reversal), including the automatic `list-item` reset of `ol`, `ul` and friends, the automatic increment of a list item (+1, or -1 in a reversed counter), and the rule that the reset of an HTML list applies only when the computed `counter-reset` is `none`. `calculatedStartOfReversedCounter` walks the scope of the reset in the render tree and applies the algorithm of the specification. `RenderCounter::valueOfListItemCounter` gives a list item its number from the counter tree.
- `CounterNode.cpp/.h`: a node keeps its increment, its set value and whether its start is calculated; `setCalculatedStart` recounts the subtree when the start changes.
- `RenderListItem.cpp/.h`: the second computation of list numbers (`startForReversedOrderedList`, `isInReversedOrderedList`, `updateValueNow`) is gone; `value()` reads the counter tree. `<li value>` and `<ol start reversed>` keep working through it.

The 6 that still fail:

- `foo-counter-reversed-007a`, `007b`, `009a` and `009b` put an `<ol>` directly inside an `<ol>` and expect its `foo` counter to behave as `list-item` does in `li-value-reversed-007` (the inner list counts only its own items, the items after it belong to the outer list). `counter-reset-reversed-siblings-004`, which passes, has the same markup with the counter `foo` and expects the opposite: the items after the inner list belong to the inner counter, as the specification's scope says. The engine follows the specification and `siblings-004`, and treats only `list-item` the way the `li-value` tests need (an `<ol>` or `<ul>` directly inside a list takes only its own items for the start).
- `li-value-reversed-009a` and `009b` have the same markup with `counter-set` on the last item after the inner list. The start values come out right; the last item shows 5 where the reference shows 26 because the reference's `list-item` of the inner list does not reach the items after it, and the engine's counter tree puts them in the scope of the inner list's reset. Giving an HTML list inside a list a scope of only its own items would change `findPlaceForCounter`, the placement of every counter, for two tests.

LayoutTests: `fast/css/counters/counter-list-item.html` no longer passes and is removed from `tests/layouttests/pass.txt` by hand. For `<ol style="counter-reset: list-item 100">` it expects the counter to read 100 in `li::before` and the marker to read 101 for the same item, two numbers for one counter. CSS Lists, the WPT tests `li-value-reversed-024` and `025` and the other browsers give 101 for both. The reference of the test writes `value="101"` and `100` side by side. See [DECISIONS.md](../../DECISIONS.md#2026-12-22-the-list-item-number-comes-from-the-counter-tree).

### Brief

1. Calculate the start of a reversed counter from its scope; read the list number of a list item from the same counter tree.
2. Dynamic updates (an item inserted or removed, a style change) rescan a reversed counter the next time it is used; nothing eagerly invalidates counters already on screen. See [STUBS.md](../../STUBS.md#reversed-counters-count-down-2026-12-22).

### Done when

- every test of [tests/css-counter-reversed-count-down.txt](tests/css-counter-reversed-count-down.txt) passes in the engine job, or is named above with the reason
- no regression against `tests/wpt/baseline.tsv`; the LayoutTests change above is recorded
- the plan, `docs/STUBS.md`, `docs/DECISIONS.md` and the README metrics say what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/RenderCounter.cpp`, `CounterNode.cpp`, `RenderListItem.cpp` and their headers

### Read only

- [the conformance gap list](../conformance-gaps.md) and `docs/ARCHITECTURE.md`
