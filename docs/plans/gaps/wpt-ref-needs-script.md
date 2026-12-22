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

### Result

Done 2026-12-22, by the first outcome above. A test of this kind is listed in `tests/reftests/needs-script.tsv` with what its handler does, and `scripts/reftest-manifest.py` leaves it out with the reason `needs-script` in `tests/reftests/excluded.tsv`. The two tests are out of the totals, not passes. The record is in `docs/STUBS.md` ("Reftest harness") and the rule in [TESTING.md](../../TESTING.md), "Reftests: which are run and how one is judged".

Why a list and not a rule: a rule for every inline event handler (`onload=`, `onclick=`) would leave out 25 more reftests that the engine runs today, and 11 of those are in `tests/golden/reftest-pass.txt` as passing, so their handlers do not decide what the page shows. The other 14 (nine `position-sticky-*` files and five others, named in `docs/STUBS.md`) were not examined. Moving a test onto the list needs its handler to be read.

An interpreter for the one-line actions was not built: two tests do not pay for a second script reader to keep up.

Measured: the manifest on the pinned WPT revision gives 18,310 selected reftests (the two are no longer among them) and 3,940 left out. The engine job passes when `tests/wpt/baseline.tsv` no longer has the two lines (16,144 tests in the subset; the job fails while they are there, because `scripts/verify/wpt.py` counts a baseline test that is missing from the run as a regression), and the quick sample is unchanged. The list [tests/wpt-ref-needs-script.txt](tests/wpt-ref-needs-script.txt) is empty.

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
