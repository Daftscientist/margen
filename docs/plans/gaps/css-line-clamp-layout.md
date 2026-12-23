# line-clamp: auto, the ellipsis string, and boxes after the clamp point

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-line-clamp-layout`. Group 172, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 209 (209 WPT reftests); the list is [tests/css-line-clamp-layout.txt](tests/css-line-clamp-layout.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 6 days |
| How sure the cause is | probable (tests and rendered pages read; the engine code was not followed to the line) |
| Related groups | 90 in the [conformance gap list](../conformance-gaps.md) |

### Cause

The properties parse, but layout only knows a number of lines. `LineClampUpdater` starts a clamp when `max-lines` has a number, so `line-clamp: auto`, which clamps by the height of the box, does nothing; a string in `block-ellipsis` is measured and placed with errors; and absolutely positioned boxes, floats and lines after the clamp point are still shown.

Examples: `css/css-inline/text-box-trim/text-box-trim-line-clamp-001.html`, `css/css-overflow/line-clamp/line-clamp-auto-045.html`.

### Brief

1. Clamp by the block size when `continue` discards or collapses and `max-lines` is `auto`.
2. Lay out the ellipsis with the text of the line: its font, its direction, and the string of `block-ellipsis`.
3. Hide what comes after the clamp point: floats, positioned boxes, and blocks with a formatting context of their own.

### Done when

- every test of [tests/css-line-clamp-layout.txt](tests/css-line-clamp-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/LineClampUpdater.h`
- `webkit/Source/WebCore/layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineFormattingUtils.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
