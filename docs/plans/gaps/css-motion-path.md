# offset-path: url() to a shape, and ray()

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-motion-path`. Group 214, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 12 (12 WPT reftests); the list is [tests/css-motion-path.txt](tests/css-motion-path.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `svgdom` |
| Effort estimate | 2 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

`offset-path: url(#shape)` follows the path without the position and the size of its box (7 tests). `ray()` with a box and `offset-position: normal` starts at the wrong point.

Examples: `css/motion/offset-path-ray-coord-box-offset-position-normal-001.html`, `css/motion/offset-path-url-003.html`.

### Brief

1. Place the path of an SVG element in the coordinate box of the element that moves.
2. Read the starting point of `ray()` from the coordinate box.

### Done when

- every test of [tests/css-motion-path.txt](tests/css-motion-path.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/`
- tests next to the code you change, and this brief if the cause turns out to be different
