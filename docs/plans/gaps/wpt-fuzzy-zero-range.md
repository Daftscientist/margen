# Equal images fail where a test's fuzzy range starts above zero for one of its two numbers

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-fuzzy-zero-range`. Opened by the package `gap-paint` (2026-12-22) with painting tests that were in no group.

| | |
|---|---|
| Tests in this group | 8 (8 WPT reftests); the list is [tests/wpt-fuzzy-zero-range.txt](tests/wpt-fuzzy-zero-range.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner) |
| Effort estimate | 0.2 days |
| How sure the cause is | checked (the tests were rendered next to their references, and the engine code was read) |
| Result | Done. 8 of 8 pass with the package's changes outside its paths, 0 without them. |

### Cause

The tests allow, for example, 0 to 1 levels of difference on 100 to 1,000 pixels. The runner asks for both ranges, so a page that equals its reference exactly fails.

### Brief

The web-platform-tests runner counts equal images as a pass when either range starts at 0. `reftest.cpp` has to do the same. Two of the eight tests (`gradient-eval-006`, `-008`) also needed the wide-gamut gradients of the group `paint-gradients`.

### Done when

- every test of [tests/wpt-fuzzy-zero-range.txt](tests/wpt-fuzzy-zero-range.txt) passes in the engine job, with no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline
- `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/Margen/reftest.cpp`
