# WPT case reader counts test calls that are commented out

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-harness-commented-calls`. Rank 3 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 32 (32 WPT cases); the list is [tests/harness-commented-calls.txt](tests/harness-commented-calls.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The reader that turns testharness calls into cases does not remove JavaScript comments, so lines such as // test_valid_value("float", "start") become cases that no browser runs and nothing can pass.

### Brief

1. Strip // and /* */ comments (outside strings) before extracting calls.
2. Run the engine job: the 32 cases drop out of the run and out of tests/wpt/baseline.tsv; they were FAIL there, so no PASS row is lost. Record the new totals in tests/wpt/README.md.

Note: The 32 cases are in 14 files (overflow-valid, float-valid, the max-/min-/logical size valid files, background-computed, flex-valid and others); in each the commented line is one the specification marks "not yet supported by browsers".

### Done when

- the 32 tests of [tests/harness-commented-calls.txt](tests/harness-commented-calls.txt) are no longer counted as failures: each is either passing or removed from the totals with its reason written in `docs/STUBS.md`; none is turned into a pass by weakening the comparison
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `scripts/verify/wpt_cases.py`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
