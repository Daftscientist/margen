# clip-path on inlines and with reference boxes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-clip-path-boxes`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 17 (17 WPT reftests); the list is [tests/paint-clip-path-boxes.txt](tests/paint-clip-path-boxes.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `rendertree` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 3 of 17 pass. |

### Cause

`clip-path` did nothing on an inline element, and a reference box without a shape ignored the corners of the box.

### Brief

Inlines are clipped to a shape in their box, and a box keyword clips to the corners that `border-radius` and `corner-shape` give that box.

What remains:

| Tests | Cause | Owner |
|---|---|---|
| `clip-path-inline-001` to `-003`, `clip-path-reference-box-004` | An inline that is broken over several lines. These four tests measure it by its first box, and WebKit's own LayoutTest `css3/masking/clip-path-on-split-inline.html` by the rectangle around all boxes. The specification does not say which. The LayoutTest passes today, so the rectangle stays; taking the first box is one line in `boxOfInline` and passes the four. | decision |
| `clip-path-inline-007`, `-009`, `-010`, `clip-path-rect-003`, `clip-path-xywh-003`, `clip-path-round-zero-size` | Antialiased edges of the clip. | `pixpaint` |
| `clip-path-element-userSpaceOnUse-003`, `-004` | Percentages in a `<clipPath>` that is used by a box resolve against the wrong size. | `rendertree` |
| `clip-path-with-transform-and-zoom`, `clip-path-path-with-zoom-002` | `zoom` is not applied to a `<clipPath>` and to `path()`. | `rendertree` |

### Done when

- every test of [tests/paint-clip-path-boxes.txt](tests/paint-clip-path-boxes.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/paint/g5/h/`
