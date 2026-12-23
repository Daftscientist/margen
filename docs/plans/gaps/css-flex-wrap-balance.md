# flex-wrap: balance and flex-line-count

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-flex-wrap-balance`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 29 (29 WPT reftests); the list is [tests/css-flex-wrap-balance.txt](tests/css-flex-wrap-balance.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `svgdom`, `boxlayout` |
| Effort estimate | 4 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

`flex-wrap: balance` and `flex-line-count` (CSS Flexbox 2) do not parse, so the containers wrap as with `flex-wrap: nowrap` or their declaration is dropped. The property table has no `balance` keyword and no `flex-line-count`, and the flex layout has no step that chooses the line breaks.

### Brief

1. Add `balance` to `flex-wrap` and add `flex-line-count` to `CSSProperties.json`, with their computed values.
2. In `FlexFormattingContext::computeFlexLines` (and the intrinsic sizes in `RenderFlexibleBoxLayout.cpp`), choose the breaks for the smallest largest line, with at least `flex-line-count` lines. `text-wrap: balance` (`InlineContentConstrainer.cpp`) has the same kind of search.

### Done when

- every test of [tests/css-flex-wrap-balance.txt](tests/css-flex-wrap-balance.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`, `crates/cssparse/`, `crates/svgdom/` (the style members)
- `webkit/Source/WebCore/layout/formattingContexts/flex/`
- `webkit/Source/WebCore/layout/algorithms/g5/f/`
