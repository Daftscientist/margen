# initial-letter: size, sinking, and the lines around it

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-initial-letter-layout`. Group 194, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 63 (63 WPT reftests); the list is [tests/css-initial-letter-layout.txt](tests/css-initial-letter-layout.txt) |
| First goal (stage) | layout |
| Crates | `cssparse`, `cssstyle`, `boxlayout`, `rendertree` |
| Effort estimate | 6 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 24 in the [conformance gap list](../conformance-gaps.md) |

### Cause

Only `-webkit-initial-letter` exists, so the declaration is dropped in every test and the letter keeps its own font size. The older groups 22 and 24 cover the names; these tests need the layout as well.

Examples: `css/css-inline/initial-letter/Initial-letter-breaking-rtl.html`, `css/css-inline/initial-letter/initial-letter-drop-initial-srl.html`.

### Brief

1. Start when the unprefixed name is in (group 24).
2. Size the letter to the lines it spans, sink or raise it, and exclude its box from the lines beside it.
3. Check vertical and right-to-left text, ruby and floats, which most of the tests vary.

### Done when

- every test of [tests/css-initial-letter-layout.txt](tests/css-initial-letter-layout.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/InlineLineBuilder.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
