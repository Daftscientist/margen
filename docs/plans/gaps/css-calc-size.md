# calc-size()

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-calc-size`. Group 219, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 20 (20 WPT reftests); the list is [tests/css-calc-size.txt](tests/css-calc-size.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The function is not implemented. It appears only in the comments that quote the grammar of the size properties.

Examples: `css/css-values/calc-size/calc-size-aspect-ratio-001.html`, `css/css-values/calc-size/calc-size-flex-006.html`.

### Brief

1. Parse it for the size properties, with `size` in the calculation, and compute it.
2. Use the size of the basis when the used size is computed, and interpolate it.

### Done when

- every test of [tests/css-calc-size.txt](tests/css-calc-size.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/style/values/sizing/`
- tests next to the code you change, and this brief if the cause turns out to be different
