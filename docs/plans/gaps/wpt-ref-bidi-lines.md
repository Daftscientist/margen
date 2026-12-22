# Bidirectional text in lines with inline boxes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-bidi-lines`. Rank 87 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 2 (2 WPT reftests); the list is [tests/wpt-ref-bidi-lines.txt](tests/wpt-ref-bidi-lines.txt) |
| First goal (stage) | layout |
| Crates | `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

Not yet found; both tests have right-to-left text next to inline boxes, and the line is reordered differently from the reference.

### Brief

1. Diff the render against its reference and name the rule; split this group when the cause is known.

Note: Tests: inline-formatting-context-023 and white-space-collapsing-bidi-001.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-inline-floats`): 1 of 2 passes. Both tests were rendered next to their references. The test that passes without a patch left the list; 1 remain.

| Test | Cause | State |
|---|---|---|
| `white-space-collapsing-bidi-001` | A space after another space and a bidi control character was kept. `Line` now looks past the control characters. | Passes. |
| `inline-formatting-context-023` | The sub-pixel step of [group 44](wpt-ref-subpixel-text-offset.md#result): identical with Ahem. | Fails. Same layout. |

### Done when

- every test of [tests/wpt-ref-bidi-lines.txt](tests/wpt-ref-bidi-lines.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
