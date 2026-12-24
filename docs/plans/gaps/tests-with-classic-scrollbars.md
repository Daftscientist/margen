# Tests that need scroll bars that take up space

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-tests-with-classic-scrollbars`. Opened by the package `gap-layout-f` (2026-12-23) with tests of earlier groups that still fail for a cause of their own.

| | |
|---|---|
| Tests in this group | 1 (1 WPT reftest); the list is [tests/tests-with-classic-scrollbars.txt](tests/tests-with-classic-scrollbars.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner) |
| Effort estimate | 1 days |
| How sure the cause is | checked (the test, its reference and the engine code were read, and the page was compared with Chrome) |

### Cause

The reference of `content-height-with-scrollbars` is right only when `overflow: scroll` leaves less than the 100px of the container for its content. The test then wraps its second item into a new column. Margen draws overlay scroll bars, as WebKitGTK does, and these take up no space: both items fit under each other, which is the correct layout without space for scroll bars. WPT does not say which kind a browser must have. Chrome passes with its classic scroll bars.

### Brief

1. Give the program that renders the reftests (`margen_reftest`) a switch for scroll bars of 15px, as the render tree dump program has it ([the dump tests](../../../tests/layouttests/dumps/README.md)), and turn it on for the tests in this list only. Then look at the whole WPT result with the switch on for all tests, to see which kind passes more.

### Done when

- every test of [tests/tests-with-classic-scrollbars.txt](tests/tests-with-classic-scrollbars.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- the reftest program and `scripts/verify/wpt.py`
