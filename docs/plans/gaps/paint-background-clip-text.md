# background-clip: text and border-area

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-background-clip-text`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/paint-background-clip-text.txt](tests/paint-background-clip-text.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `pixpaint` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 3 of 9 pass. |

### Cause

The text of descendants that have a layer of their own (positioned, translucent or transformed ones) was missing from the mask that `background-clip: text` makes.

### Brief

The mask holds the text of all descendants now, at their place in the box.

What remains are edges of letters: `clip-text-blend-mode`, `clip-text-constrain-geometry`, `clip-text-multiline-*` and `clip-text-text-decorations` compare text that is a mask with text that is drawn. Skia uses other coverage values for the two. `clip-border-area-complex-color` differs by 183 pixels at the edges of dashes.

### Done when

- every test of [tests/paint-background-clip-text.txt](tests/paint-background-clip-text.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/paint/g5/b2/`
