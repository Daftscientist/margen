# columns: the column height in the shorthand

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-columns-shorthand-height`. Opened by the package `gap-flex-table-columns` (2026-12-22).

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/css-multicol-columns-shorthand-height.txt](tests/css-multicol-columns-shorthand-height.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

CSS Multicol 2 lets the shorthand set the height of the columns (`columns: 2 / 0`) and resets `column-height` and `column-wrap` with it. The entry of `columns` in `CSSProperties.json` still has only `column-width` and `column-count`, so the declaration is dropped. The layout of rows of columns is built, so the tests should pass once the value parses.

### Brief

1. Add `column-height` and `column-wrap` to the longhands of `columns`, and the `[ / <'column-height'> ]?` part to `consumeColumnsShorthand` and to the serialization.

### Done when

- every test of [tests/css-multicol-columns-shorthand-height.txt](tests/css-multicol-columns-shorthand-height.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green; `docs/STUBS.md` says what works; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssparse/`
- `crates/cssstyle/`

### Result (`gap-decorations`, 2026-12-24)

Both tests pass. The cause and the brief were right.
