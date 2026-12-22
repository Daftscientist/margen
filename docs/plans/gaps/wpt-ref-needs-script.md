# Reftests that need script to reach their final state

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-needs-script`. Rank 78 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-ref-needs-script.txt](tests/wpt-ref-needs-script.txt) |
| First goal (stage) | harness issue |
| Crates | none (the test runner or the test lists) |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

any-link-attribute-removal.html and letter-spacing-102.xht change the page from an onload handler; the engine has no JavaScript, so the page is rendered in its start state.

### Brief

1. Decide with the owner of the runner: either list the two as "needs script" in the test manifest and exclude them from the totals (docs/STUBS.md, in the style of the other script-only tests), or add a tiny interpreter for the one-line onload actions (setAttribute, removeAttribute, style assignment). The first is the proposed outcome.

Note: Counted as failing only because the totals include them.

### Done when

- the 2 tests of [tests/wpt-ref-needs-script.txt](tests/wpt-ref-needs-script.txt) are no longer counted as failures: each is either passing or removed from the totals with its reason written in `docs/STUBS.md`; none is turned into a pass by weakening the comparison
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `scripts/run-reftests.py`
- `webkit/Source/Margen/reftest.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
