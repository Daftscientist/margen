# The engine test program reads every page as UTF-8

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-wpt-runner-page-encoding`. Group 176, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 10 (10 WPT reftests) when it was opened; 10 left in [tests/wpt-runner-page-encoding.txt](tests/wpt-runner-page-encoding.txt) |
| First goal (stage) | harness issue |
| Crates | - (a test program) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

The pages are in other encodings, named in a `<meta>` tag. `Page::loadHTML` in `webkit/Source/Margen/Engine.cpp`, which the test program uses, turns the bytes into text as UTF-8 before the parser sees them.

Examples: `html/syntax/charset/after-1kb.html`, `html/syntax/charset/in-svg.html`.

### Brief

1. Give the bytes to the document's own decoder, which reads the byte order mark and the `<meta>` tag.

### Result (`gap-css-f`, 2026-12-24)

All 10 pass with the package's changes outside its paths, 0 without them.

The cause was right. `Page::loadBytes()` is new: it takes the bytes of a file and decodes them with the document's own decoder, by the byte order mark, else the encoding that a `<meta>` tag names, else windows-1252. The test program and the tree dump program use it for every file. `Page::loadHTML()` still takes UTF-8 text, for programs that have a string.

### Done when

- every test of [tests/wpt-runner-page-encoding.txt](tests/wpt-runner-page-encoding.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/Engine.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
