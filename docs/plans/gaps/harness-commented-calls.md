# WPT case reader counts test calls that are commented out

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-harness-commented-calls`. Rank 3 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 32 (32 WPT cases); the list is [tests/harness-commented-calls.txt](tests/harness-commented-calls.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read); fixed |

### Cause

The reader that turns testharness calls into cases does not remove JavaScript comments, so lines such as // test_valid_value("float", "start") become cases that no browser runs and nothing can pass.

### Status

Done on 2026-12-22 by `strip_js_comments` in `scripts/verify/wpt_cases.py`: the reader blanks `//` and `/* */` comments (outside strings, newlines kept) before it looks for helper calls. Measured in the engine job:

| | Before | After |
|---|---|---|
| Cases in the subset | 16,146 | 16,114 |
| Passing | 14,345 | 14,344 |
| Failing | 1,801 | 1,770 |

What changed, test by test:

- 32 failing cases are gone: the commented-out calls of the list in [tests/harness-commented-calls.txt](tests/harness-commented-calls.txt). The list is empty now.
- 2 passing cases are gone too, from the same file, `css/css-box/parsing/overflow-valid.html`: `overflow: visible hidden` and `overflow: auto scroll` were commented out like the others, and the engine happened to accept them. They were never tests, so their `PASS` rows left `tests/wpt/baseline.tsv`; the run reported them as regressions until the baseline was edited by hand, as `docs/TESTING.md` describes for an expected change.
- 2 cases appeared that the reader had hidden. A comment that ended in the word "function" (in `color-computed-color-function.html`, "Tests basic parsing of the color function") made the next call look like the definition of a function, and the reader skipped it. With the comment gone the call is read: `color(srgb 1 1 1)` passes (a new pass), and in `palette-mix-computed.html` the call after "With sign() function" is read too: the case with `calc(sign(1rem - 1px) * 10%)` fails, and belongs to the group [css-palette-mix](css-palette-mix.md) (add it to that group's list when that package updates it).
- Nothing was turned into a pass by changing a comparison.

The README metrics were refreshed with `scripts/verify/wpt-readme.py --baseline --write`. The brief's step to record the totals in `tests/wpt/README.md` was not needed: that file holds no totals, and it does not mention comments; one sentence there, that a call inside a comment is not read, belongs with the next change to that file.

### Brief

1. Strip // and /* */ comments (outside strings) before extracting calls.
2. Run the engine job: the 32 cases drop out of the run and out of tests/wpt/baseline.tsv; they were FAIL there, so no PASS row is lost. Record the new totals in tests/wpt/README.md.

Note (before the fix): The 32 cases are in 14 files (overflow-valid, float-valid, the max-/min-/logical size valid files, background-computed, flex-valid and others); in each the commented line is one the specification marks "not yet supported by browsers".

### Done when

- the 32 tests of [tests/harness-commented-calls.txt](tests/harness-commented-calls.txt) are no longer counted as failures: each is either passing or removed from the totals with its reason written in `docs/STUBS.md`; none is turned into a pass by weakening the comparison
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `scripts/verify/wpt_cases.py`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
