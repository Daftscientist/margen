# A block inside an inline together with floats or a relative position

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-wpt-ref-block-in-inline`. Rank 83 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 4 (4 WPT reftests); the list is [tests/wpt-ref-block-in-inline.txt](tests/wpt-ref-block-in-inline.txt) |
| First goal (stage) | paint |
| Crates | `paintcompose` |
| Effort estimate | 3 days |
| How sure the cause is | checked (every test rendered next to its reference; see the result below) |

### Cause

A block-level child of an inline splits the line; in these tests a float or a position: relative span in the split inline lands in the wrong place (differences start at the top left corner).

### Brief

1. Diff each of the four renders and name the rule (anonymous block split, float next to a split, relative offset of the continuation); split the group.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Result

Done on 2026-12-22 (package `gap-block-floats`): 2 of 4 pass, both before this package. The layout of the other two is right; the difference is paint, so the group belongs to the crate that paints blocks and layers.

| Test | Cause | State |
|---|---|---|
| `block-in-inline-relpos-002` | The float is in an inline box with `position: relative`. Its containing block paints it and does not add the offset of the inline box. | Fails, also in Firefox and Safari. |
| `block-in-inline-float-in-layer-001` | The same with a layer: the inline box has a filter, and the containing block paints the float outside of that layer, without the filter. | Fails, also in Safari. |

### Done when

- every test of [tests/wpt-ref-block-in-inline.txt](tests/wpt-ref-block-in-inline.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/rendering/RenderBlockFlow.cpp`
- `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `boxlayout-2 and g5-modern` owns part of the same paths; start after it merges or coordinate the paths
