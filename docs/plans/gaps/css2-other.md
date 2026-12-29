# CSS 2: first-letter with quotes, table captions with overflow, and small differences

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-css2-other`. Group 195, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 39 (39 WPT reftests); the list is [tests/css2-other.txt](tests/css2-other.txt) |
| First goal (stage) | layout |
| Crates | `rendertree`, `boxlayout`, `stylecompose` |
| Effort estimate | 4 days |
| How sure the cause is | unconfirmed (a first grouping by the failing pages; start by confirming it, and split the group when the causes differ) |

### Cause

Small groups of their own: `::first-letter` takes the quote and not the letter after it when the quote is generated or in another box; `overflow: hidden` on a table with a caption does not clip the table; `::first-line` is not passed on in some nested blocks. About a third differ by one pixel in the place of text.

Examples: `css/CSS2/bidi-text/bidi-003.xht`, `css/CSS2/fonts/fonts-012.xht`.

`abspos-inline-007.xht` passes since 2026-12-23 (`gap-layout-f`) and left the list: the containing block that a positioned inline makes goes from its first line box to its last one.

`first-letter-nested-006.xht` passes since 2026-12-29 (`rendertree-complete`) and left the list: the search for the first letter goes on behind white space and empty inline boxes.

### Brief

1. Fix the first three: about 15 tests.
2. List the others with their difference.

### Done when

- every test of [tests/css2-other.txt](tests/css2-other.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `margen-build` of the touched crates is green
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `crates/rendertree/native/Source/WebCore/rendering/updating/RenderTreeBuilderFirstLetter.cpp`
- `webkit/Source/WebCore/layout/algorithms/g5/t/`
- tests next to the code you change, and this brief if the cause turns out to be different
