# overflow: clip with a scrolling axis stays clip

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-overflow-clip-keyword`. Rank 41 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/css-overflow-clip-keyword.txt](tests/css-overflow-clip-keyword.txt) |
| First goal (stage) | style |
| Crates | `cssstyle` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The style adjuster turns clip into hidden when the other axis is scrollable; the test expects "auto clip", "clip scroll" and the like to keep both values (CSS Overflow 4 changed this).

### Brief

1. Drop that adjustment; check overflow: clip with visible and with scroll containers in layout (clip with a scroller must not create a scroll container).

### Done when

- every test of [tests/css-overflow-clip-keyword.txt](tests/css-overflow-clip-keyword.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- `crates/cssstyle/native/Source/WebCore/style/StyleAdjuster.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
