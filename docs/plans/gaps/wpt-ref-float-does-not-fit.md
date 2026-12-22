# Floats that do not fit beside the line are placed too high or overlap

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-float-does-not-fit`. Rank 55 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 12 (12 WPT reftests); the list is [tests/wpt-ref-float-does-not-fit.txt](tests/wpt-ref-float-does-not-fit.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 4 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

A float wider than the space left on the line must move down until it fits (CSS 2 rules 3 and 7, and the nowrap cases); the engine leaves it beside the line, so it overlaps the content or sits at the top.

### Brief

1. Reproduce with floats-rule3-outside-left-002 and fix the placement in the float algorithm (the available-width check against the line box before placing).
2. Check the line-wrap-shifted and zero-height/zero-width cases separately; they may need their own rule.

Note: 12 tests.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wpt-ref-float-does-not-fit.txt](tests/wpt-ref-float-does-not-fit.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/floats/`
- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
