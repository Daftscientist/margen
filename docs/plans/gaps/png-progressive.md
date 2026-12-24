# PNG: images that stop in the middle

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-png-progressive`. Group 173, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 31 (31 WPT reftests) when it was opened; none left in [tests/png-progressive.txt](tests/png-progressive.txt) |
| First goal (stage) | paint |
| Crates | `imgcodec` |
| Effort estimate | 1 day |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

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

### Result (`gap-paint-2`, 2026-12-24)

31 of 31 pass.

Checked causes, and what was done:

- **The decoder gave up on a file that ends early**, and threw away the rows it had. It now shows the rows it has, and for an interlaced file its last full pass. Decoding fails only when no pixel was read. The checks on sizes and offsets are unchanged.
- **A chunk whose type is not made of letters** stopped the whole file. When the type says that the image can be shown without it, it is skipped.
- **`cICP`** wins over `iCCP` and `gAMA` for the SDR colour spaces. The HDR ones are in [STUBS.md](../../STUBS.md).

`crates/support/imgcodec/tests/png.rs` tests files that are cut before the first row and between the passes, such a chunk, and `cICP`.
