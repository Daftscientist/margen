# initial-letter: size, sinking, and the lines around it

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css-initial-letter-layout`. Group 194, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 63 (63 WPT reftests); the list is [tests/css-initial-letter-layout.txt](tests/css-initial-letter-layout.txt) |
| First goal (stage) | layout |
| Crates | `cssparse`, `cssstyle`, `boxlayout`, `rendertree` |
| Effort estimate | 6 days |
| Status | started (2026-12-23, `gap-css-e`): the unprefixed name is in, and 3 of 63 pass |
| How sure the cause is | checked (tests, rendered pages and engine code read) |
| Related groups | 24 in the [conformance gap list](../conformance-gaps.md) |

### Cause

`initial-letter` is read since group 24, without the keywords `drop` and `raise`. When the group was opened only `-webkit-initial-letter` was, so the letter kept its own font size in every test. What the other tests need is the layout; their failures have not been read again with the name in place.

Examples: `css/css-inline/initial-letter/Initial-letter-breaking-rtl.html`, `css/css-inline/initial-letter/initial-letter-drop-initial-srl.html`.

### Brief

1. Read `drop` and `raise` ([STUBS.md](../../STUBS.md#renamed-properties-and-second-values-2026-12-22)), and look again at what each test shows.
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
