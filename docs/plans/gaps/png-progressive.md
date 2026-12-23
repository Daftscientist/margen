# PNG: images that stop in the middle

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-png-progressive`. Group 173, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 31 (31 WPT reftests); the list is [tests/png-progressive.txt](tests/png-progressive.txt) |
| First goal (stage) | paint |
| Crates | `imgcodec` |
| Effort estimate | 1 day |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

An interlaced PNG file that ends after a pass should show what it has. Margen shows nothing (29 tests). One more test is about an unknown chunk with an error, and one about colour information in a `cICP` chunk.

Examples: `png/cICP-wins.html`, `png/progressive/P_5x3-progressive.html`.

### Brief

1. Find where the partial picture is dropped: the decoder writes rows of each pass into its buffer, so the frame or the image that holds it probably refuses an incomplete frame when all the data has arrived.
2. Add a test with a cut file to `crates/support/imgcodec/tests/png.rs`.

### Done when

- every test of [tests/png-progressive.txt](tests/png-progressive.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/support/imgcodec/native/Source/WebCore/platform/image-decoders/png/PNGImageDecoder.cpp`
- `crates/support/imgcodec/tests/png.rs`
- tests next to the code you change, and this brief if the cause turns out to be different
