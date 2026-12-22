# Reftest runner: a chain of references that loops back counts as FAIL

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-cyclic-references`. Rank 34 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/wpt-ref-cyclic-references.txt](tests/wpt-ref-cyclic-references.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 0.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The four tests render pixel-identical to their references, but each reference lists the test itself or a sibling as its own match reference, and the runner treats any cycle as a failure.

### Brief

1. Treat a cycle as satisfied when the images in it are equal (the chain is then consistent), as WPT's own runner does; keep a failing mismatch inside a cycle a failure. Add a runner test with a synthetic cycle.

Note: The tests (floats-placement-vertical-004 and the three text-indent-115 files) are known to loop; nothing in the engine is wrong.

### Done when

- the 4 tests of [tests/wpt-ref-cyclic-references.txt](tests/wpt-ref-cyclic-references.txt) are no longer counted as failures: each is either passing or removed from the totals with its reason written in `docs/STUBS.md`; none is turned into a pass by weakening the comparison
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `scripts/run-reftests.py`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
