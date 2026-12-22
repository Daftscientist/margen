# inline-block with vertical-align: bottom and a bottom margin

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-inline-block-valign-margin`. Rank 60 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/wpt-ref-inline-block-valign-margin.txt](tests/wpt-ref-inline-block-valign-margin.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

With vertical-align: bottom the margin box of the inline-block must align to the line box bottom; the engine adds the margin below that and drops the block about 200px.

### Brief

1. Use the margin box height in the bottom alignment, add a test with a margin of 0 and one with a large margin.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 0 of 4 pass. The first guess (the margin is added below the line) is wrong. The four tests share the reference of `margin-bottom-applies-to-009`, two 10px bars 50px apart. Their own inline-block is 200px high, so no engine can make the two pages the same. The list keeps the 4 tests that do not pass in this tree.

| Test | Cause | State |
|---|---|---|
| `margin-bottom-applies-to-012` to `-015` | The mismatch between test and reference above. | Fails. Nothing to fix in the engine. |

### Done when

- every test of [tests/wpt-ref-inline-block-valign-margin.txt](tests/wpt-ref-inline-block-valign-margin.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
