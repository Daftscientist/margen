# text-combine-upright and upright text

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-writing-modes-combine`. Group 210, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 20 (20 WPT reftests); the list is [tests/css-writing-modes-combine.txt](tests/css-writing-modes-combine.txt). Opened with 21 |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout` |
| Effort estimate | 3 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |

### Cause

`text-combine-upright: all` does nothing in generated content, `digits` is not supported, and the combined text differs by a pixel in size from the reference. Mongolian text and right-to-left upright text are placed differently.

Examples: `css/css-writing-modes/direction-upright-001.html`, `css/css-writing-modes/text-combine-upright-line-breaking-rules-001.html`.

### Brief

1. Combine the text of `::before` and `::after`.
2. Add `digits`, or record that it is left out.
3. Then look at the small differences.

### Done when

- every test of [tests/css-writing-modes-combine.txt](tests/css-writing-modes-combine.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/layout/integration/LayoutIntegrationBoxTreeUpdater.cpp`
- `crates/rendertree/native/Source/WebCore/rendering/updating/ElementRendererFactory+Text.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
