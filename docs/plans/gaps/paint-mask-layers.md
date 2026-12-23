# Masks: <mask> elements as layers, mask-clip: no-clip, one mask per fragment

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-mask-layers`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 9 (9 WPT reftests); the list is [tests/paint-mask-layers.txt](tests/paint-mask-layers.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 4 of 9 pass. |

### Cause

A mask layer that refers to a `<mask>` element was drawn like an image, shape by shape and always by its luminance; a mask with `no-clip` was still cut at the border box.

### Brief

A `<mask>` element is painted as one picture, in the coordinates of the border box and within its own region, by luminance or alpha as `mask-mode` and `mask-type` say.

What remains:

| Tests | Cause | Owner |
|---|---|---|
| `mask-clip-3`, `mask-clip-8` | `mask-clip` and `mask-origin` have no `fill-box`, `stroke-box` and `view-box` in the style values (`FillBox`). | `cssstyle` |
| `mask-image-ib-split`, `-2` | The mask of an inline that is split by a block is not applied to the block. | `rendertree` |
| `backdrop-filter-good-and-bad-mask-image` | One pixel, by one level. | `pixpaint` |

### Done when

- every test of [tests/paint-mask-layers.txt](tests/paint-mask-layers.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/rendering/`
- `crates/paintcompose/native/Source/WebCore/paint/g5/svg-res/`
