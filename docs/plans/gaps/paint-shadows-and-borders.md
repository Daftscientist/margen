# Shadows, rounded corners and border images: spread radii, fragments, whole tiles

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-shadows-and-borders`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 14 (14 WPT reftests); the list is [tests/paint-shadows-and-borders.txt](tests/paint-shadows-and-borders.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `paintlist`, `rendertree` |
| Effort estimate | 3 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 6 of 14 pass with the package's changes outside its paths, 5 without them. |

### Cause

A shadow with spread had corners that were too round, an inset shadow that fills its box painted over the border, a fragment of an inline shrank its corners for the ones it does not have, and `border-image-repeat: round` rounded the number of tiles up.

### Brief

The radii of shadows follow CSS Borders 4.

What remains:

| Tests | Cause | Owner |
|---|---|---|
| `slice-inline-fragmentation-001`, `-002`, `block-in-inline-fragmentation-001` | The shadow of a sliced inline is cut from the shadow of the whole box, so it has no edge at a line break. | `paintcompose` |
| `box-shadow-radius-001` | 67 pixels in the seam between two borders. | `pixpaint` |
| `border-radius-013` | The corners of a replaced element cut its content where they should not. | `rendertree` |
| `border-image-repeat-round-003`, `-round-stretch-001`, `-stretch-round-001` | The tiles are right; the inline-block sits 2 to 3 pixels lower than in the reference. | layout |

### Done when

- every test of [tests/paint-shadows-and-borders.txt](tests/paint-shadows-and-borders.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/rendering/`
