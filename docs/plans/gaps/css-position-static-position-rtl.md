# Static position in text that runs in the other direction

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-position-static-position-rtl`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 19 (19 WPT reftests); the list is [tests/css-position-static-position-rtl.txt](tests/css-position-static-position-rtl.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout`, `rendertree` |
| Effort estimate | 3 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

An absolutely positioned box without `left` and `right` goes where it would have been in the text. In these tests the text around it and its container have different directions. The inline layout gives the position of the box at the edge of the line that belongs to the direction of the container, without the direction of the run that the box is in. The tests are the same nine cases alone, in columns and in nested columns, so one change should fix all. In browsers only Chrome passes them, and most are marked tentative.

### Brief

1. Give the static position of an inline-level box from the bidi level of the run it is in (`InlineDisplayContentBuilder`), and record on which side of that position the box starts.
2. Use that side in `PositionedLayoutConstraints` in place of the direction of the parent.

### Done when

- every test of [tests/css-position-static-position-rtl.txt](tests/css-position-static-position-rtl.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/display/`
- `crates/rendertree/native/Source/WebCore/rendering/PositionedLayoutConstraints.cpp`
