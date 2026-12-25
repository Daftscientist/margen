# Grid and flexbox tests whose reference does not follow the specification or needs another font

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-grid-tests-against-reference`. Opened by the package `gap-grid-lanes` (2026-12-22) with tests of `css/css-grid` that were in no group.

| | |
|---|---|
| Tests in this group | 36 (2 WPT cases and 34 WPT reftests) when it was last counted; `row-reverse-dense-packing-multi-span-001` passes since dense packing prefers the earlier of two equally high places (2026-12-24), and 35 are left in [tests/grid-tests-against-reference.txt](tests/grid-tests-against-reference.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test lists) |
| Effort estimate | 1 days |
| How sure the cause is | checked (the test, its reference and the engine code were read) |

### Cause

The test page has the layout the specification asks for; the reference has another one, contradicts another test that passes, or differs only in the width of a font.

### Brief

Each of these was compared with its reference and with the specification. None is changed, skipped or taken out of the run.

| Tests | What the reference does |
|---|---|
| `grid-lanes-intrinsic-sizing-rows-003-mix1`, `-003-mix2`, `-004-mix1`, `-004-mix2` | Has the container width written into it from before the vertical text wraps, so its items overflow the container. Ours fits the content. |
| `*/track-sizing/grid-lanes-subgrid-flex`, `*/grid-lanes-subgrid-intrinsic-sizing`, `grid-lanes-subgridded-to-grid/track-sizing/grid-lanes-subgrid` | Gives column 1 the width of an item that is in columns 2 and 3, or places an item beside the line its subgrid gives it. |
| `grid-lanes-subgridded-to-grid-lanes/row/grid-lanes-subgrid-005a` | Is as wide as two words where the container has `width: min-content` and the words can wrap. A normal grid with the same content is as wide as one word. |
| `independent-formatting-context` (row and column) | Stretches items with an automatic size in the stacking axis. The alignment tests that pass (`grid-lanes/alignment/`) need `normal` to be `start` there. |
| `grid-lanes-subgridded-to-grid/{row,column}/grid-lanes-subgrid-002a`; `grid-lanes-justify-content-003` passes since 2026-12-22 with the bundled fonts, in which `1ch` is 6px | Writes widths such as 18px for `3ch`, or adds up rounded columns of `1ch`. In the font of the test machine `1ch` is 6.02px, so an edge moves by a pixel. |
| `column-justify-items-center-001`, `column-dense-packing-001` | The boxes are the same; 49 and 6 pixels of text differ in their anti-aliasing (text at a fraction of a pixel). |
| `column-grid-lanes-justify-self-003` | Is a normal grid in which each item sizes only its own `1fr` column. In grid lanes, an item that is placed automatically contributes to every track. |
| `row-line-names-008` | Three of its sixteen boxes have `direction: rtl` and another row than the same box with `ltr`. The direction does not change the order of rows. |
| `grid-abspos-staticpos-align-self-safe-outer-cb-001` | Has the item at `top: 6px`, which neither `center` nor its safe fallback gives. |
| `row-item-minmax-img-002` | Is a normal grid that is 4px wide around an image that is 104px wide: the image counts with the width that its zero height gives, and is then laid out with its natural width. The grid lanes container is as wide as the image. |
| `subgrid-item-with-margin-left-auto` | Has another sentence of text than the test. |
| `grid-template-{columns,rows}-intrinsic-auto-repeat-computed-withcontent`, one case each | Keeps three repeated tracks open for one item that spans one track. The other `auto-fit` cases of the same files collapse all tracks but one, and pass. |

Moved here from groups 110, 113 and 118 by `gap-layout-f` (2026-12-23):

| Tests | What the reference does |
|---|---|
| `grid-item-content-baseline-001` to `-004` | Moves the content of an item with the opposite block direction by a margin on the wrong side. `-003` also expects the added space inside the padding. |
| `grid-item-mixed-baseline-001` | Has `align-self: baseline` on an item that has `self-start` in the test. |
| `grid-baseline-justify-001` | Aligns vertical text by its alphabetic baseline; vertical text has a central one. Chrome gives the same page as ours. |
| `grid-lanes-grid-item-content-baseline-001` | Aligns baselines in the stacking axis, which CSS Grid 3 (section 6.5) excludes. |
| `flex-abspos-align-self-safe-outer-cb-001`, `-002` | In the two containers with vertical text, applies `safe` to the other axis than the one that `align-self` works in. Chrome does the same. Ours keeps the box from going past the start edge ([CSS Align 3, section 4.4.1.2](https://drafts.csswg.org/css-align-3/#auto-safety-position)). |
| `column-subgrid-orthogonal-writing-mode-001`, `-002` | Forces a line break in vertical text that has room for one line ([CSS Writing Modes 4, section 7.3](https://drafts.csswg.org/css-writing-modes-4/#orthogonal-auto)). Chrome passes the first and fails the second. |
| `firefox-bug-1881495` | Breaks a line before a word that fits only because of the negative margin after it. The reference of `css/css-text/hanging-punctuation/hanging-punctuation-first-and-last-together.html`, which passes, needs the word to stay on the line. The break was tried on 2026-12-23 and taken out again: it moves the failure from one test to the other. Chrome breaks in both. |

1. When the WPT revision is moved, compare these tests again and take the ones whose reference changed out of this list.
2. The anti-aliasing cases have the cause of [group 44](wpt-ref-subpixel-text-offset.md); check them when that one changes.

### Done when

- a newer WPT revision has a reference that agrees with the specification and the test passes, or the test is gone
- no regression against `tests/wpt/baseline.tsv`

### May edit

- tests/wpt/ (the pinned revision and the baseline)
