# Auto margins on a block box, and max-height separating margins

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-block-width-margin-edge`. Rank 85 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-ref-block-width-margin-edge.txt](tests/wpt-ref-block-width-margin-edge.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 1.5 days |
| How sure the cause is | unconfirmed (first guess from the failing output or the pixel difference; confirm before building) |

### Cause

Not yet found; margin-auto-on-block-box (centered block with auto margins) and max-height-separates-margin (a max-height that clips the box so its margin no longer collapses with the child) both differ by block margin.

### Brief

1. Diff the two renders and name the rule.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/wpt-ref-block-width-margin-edge.txt](tests/wpt-ref-block-width-margin-edge.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/block/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
