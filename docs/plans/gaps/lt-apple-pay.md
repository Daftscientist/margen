# Apple Pay buttons and -webkit-named-image

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-apple-pay`. Rank 6 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 20 (20 LayoutTests); the list is [tests/lt-apple-pay.txt](tests/lt-apple-pay.txt) |
| First goal (stage) | paint |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

appearance: -apple-pay-button and the -webkit-named-image() values that draw the Apple Pay and Apple-only symbols exist only in Apple's port; the GTK port renders nothing, and WebKit's own GTK expectations skip these tests.

### Brief

1. Record the scope removal in docs/STUBS.md and move the 20 tests from the failing list to a skipped list with that reason in tests/layouttests (the harness must report them as skipped, never as passed).

Note: 6 appearance-apple-pay-button tests and 14 webkit-named-image tests.

### Done when

- the 20 tests of [tests/lt-apple-pay.txt](tests/lt-apple-pay.txt) are reported as skipped with the reason, not as passed, and the totals in `tests/layouttests/README.md` say so
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `docs/STUBS.md`
- `tests/layouttests/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
