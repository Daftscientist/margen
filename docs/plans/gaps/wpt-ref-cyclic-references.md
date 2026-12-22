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

### Result

Done 2026-12-22. `evaluate()` in `scripts/run-reftests.py` now ends a chain of references where it reaches a file that is already on the chain: the comparison that led there was made, and the file's own conditions are checked where the chain first reached it, so a loop passes exactly when every comparison in it passes. A differing comparison, or a mismatch that fails, inside a loop still fails the test. `tests/reftests/test_run_reftests.py` tests it on synthetic graphs (two files pointing at each other, longer loops, a loop through the test, a failing link, a failing mismatch, any listing order); six of its cases fail on the old code.

Measured in the engine job (`scripts/margen-engine`, all steps): the 4 tests of the group pass (`floats-placement-vertical-004.xht` and the three `text-indent-115` files), and the web-platform-tests subset has 4 more passes with no regression and none missing. The list [tests/wpt-ref-cyclic-references.txt](tests/wpt-ref-cyclic-references.txt) is empty: its tests no longer fail. `tests/wpt/baseline.tsv` has to list the four as `PASS` in the same merge (a test the baseline lists as `FAIL` and that passes is only a new pass, so the job does not fail without it, but the gain is not kept).

### Done when

- the 4 tests of [tests/wpt-ref-cyclic-references.txt](tests/wpt-ref-cyclic-references.txt) are no longer counted as failures: each is either passing or removed from the totals with its reason written in `docs/STUBS.md`; none is turned into a pass by weakening the comparison
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `scripts/run-reftests.py`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
