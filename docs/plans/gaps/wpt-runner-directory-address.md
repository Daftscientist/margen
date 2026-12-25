# The test programs stop when an address names a directory

A package brief from the [groups opened when more web-platform-tests were enrolled](../wpt-coverage.md). Package id: `gap-wpt-runner-directory-address`. Group 221, opened 2026-12-23 by the package `wpt-coverage`.

| | |
|---|---|
| Tests in this group | 2 (2 WPT crash tests) when it was opened; 2 left in [tests/wpt-runner-directory-address.txt](tests/wpt-runner-directory-address.txt) |
| First goal (stage) | harness issue |
| Crates | - (a test program) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (tests, rendered pages and engine code read) |

### Cause

Two crash tests load `url('.')` or an empty address, which is a directory. `webkit/Source/Margen/FileProvider.cpp`, the file reader of the test programs, throws an exception when it opens a directory as a file. The engine is not at fault.

Examples: `css/css-lists/crashtests/chrome-bug-1377573.html`, `css/css-text/crashtests/text-wrap-balance-nested-blocks-crash.html`.

### Brief

1. Answer with "not found" when the path is not a regular file.

### Result (`gap-css-f`, 2026-12-24)

All 2 pass with the package's changes outside its paths, 0 without them.

The cause was right. The file reader of the test programs answers "not found" for anything that is not a regular file.

### Done when

- every test of [tests/wpt-runner-directory-address.txt](tests/wpt-runner-directory-address.txt) passes in the engine job, or is named in this file with its cause, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `docs/STUBS.md` says what works and what does not; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/FileProvider.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different
