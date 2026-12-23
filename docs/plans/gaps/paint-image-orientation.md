# image-orientation on backgrounds and borders, and in PNG files

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-paint-image-orientation`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 10 (10 WPT reftests); the list is [tests/paint-image-orientation.txt](tests/paint-image-orientation.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose`, `pixpaint`, `imgcodec` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Partly done. 8 of 10 pass with the package's changes outside its paths, 5 without them. |

### Cause

Backgrounds, border images and scaled content images used the size and the source rectangle of the unrotated image, and Exif data was read from JPEG files only.

### Brief

Painting maps source rectangles through the orientation, and the tiled sides of a border image are turned as its corners are (checked by `margen_paintcompose_plumbing`). The PNG decoder reads the `eXIf` chunk, and the older text form of the same data, when they stand before the image data (CSS Images 3 has later data ignored).

What remains:

| Tests | Cause | Owner |
|---|---|---|
| `image-orientation-mask-image` | The images of masks ignore `image-orientation: none`. | `paintcompose` |
| `svg-image-orientation-none` | Layout gives an SVG `<image>` the size of the rotated image. | `rendertree` (`svg-render`) |

### Done when

- every test of [tests/paint-image-orientation.txt](tests/paint-image-orientation.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `crates/paintcompose/native/Source/WebCore/rendering/`
- `crates/support/imgcodec/native/Source/WebCore/platform/image-decoders/png/`
