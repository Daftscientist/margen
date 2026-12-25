# offset-path: url() to a shape, and ray()

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-motion-path`. Group 214, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 12 (12 WPT reftests) when it was opened; 12 left in [tests/css-motion-path.txt](tests/css-motion-path.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `svgdom` |
| Effort estimate | 2 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

`offset-path: url(#shape)` follows the path without the position and the size of its box (7 tests). `ray()` with a box and `offset-position: normal` starts at the wrong point.

Examples: `css/motion/offset-path-ray-coord-box-offset-position-normal-001.html`, `css/motion/offset-path-url-003.html`.

### Brief

1. Place the path of an SVG element in the coordinate box of the element that moves.
2. Read the starting point of `ray()` from the coordinate box.

### Result (`gap-css-f`, 2026-12-24)

10 of 12 pass with the package's changes outside its paths, 0 without them.

- **`url()`** follows the shape in the element's own coordinate box, and can stand next to a box (`url(#shape) padding-box`). The path is read when the element is placed: the shape's size can come from its style, which may not be there earlier. A `url()` that names no shape is a path of one point.
- **`ray()`** with `offset-position: normal` starts at the centre of its box, and the angle to a corner is right for angles above 270 degrees.
- **`offset-rotate: auto`** uses the direction of the curve itself. It was the direction of the short straight piece that the curve is measured in, which is up to a third of a degree off.

What is left:

| Test | Cause |
|---|---|
| `offset-path-url-003`, `-004` | 102 and 83 pixels at the edges of a box differ by at most 11 of 255. The box is turned by 179.99999 degrees and not by 180, because lengths along a circle are added up in single precision |

### Done when

- every test of [tests/css-motion-path.txt](tests/css-motion-path.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/`
- tests next to the code you change, and this brief if the cause turns out to be different
