# Apple system fonts (-apple-system, system-ui design variants, system-font-width)

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-lt-apple-system-fonts`. Rank 2 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 35 (35 LayoutTests); the list is [tests/lt-apple-system-fonts.txt](tests/lt-apple-system-fonts.txt) |
| First goal (stage) | paint |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

-apple-system-*, font-design and width variants and the variable system font are macOS and iOS system fonts; WebKit's GTK expectations skip them.

### Brief

1. Record the scope removal in docs/STUBS.md and skip the 35 tests with that reason in tests/layouttests.

Note: -apple-system-* 19, design-system-ui 6, system-font-width 7 (and 3 others of the same kind).

### Done when

- the 35 tests of [tests/lt-apple-system-fonts.txt](tests/lt-apple-system-fonts.txt) are reported as skipped with the reason, not as passed, and the totals in `tests/layouttests/README.md` say so
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `docs/STUBS.md`
- `tests/layouttests/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
