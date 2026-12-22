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

1. Drop that adjustment; check overflow: clip with visible and with scroll containers in layout (the clip axis is clipped without scrolling).

### Result

Done 2026-12-22. The style adjuster no longer turns `clip` into `hidden` next to a scrolling axis; `visible` still becomes `auto` there ("visible hidden" computes to "auto hidden", "clip visible" stays "clip visible"). All 6 tests pass in the engine job, with no regression. The choice is in [DECISIONS.md](../../DECISIONS.md#2026-12-22-overflow-clip-stays-clip-next-to-a-scrolling-axis-and-what-three-computed-value-groups-turned-out-to-be-gap-style-builder).

What the change left for another package, done since by `gap-style-followups` (2026-12-22): `RenderElement::hasPotentiallyScrollableOverflow()` (`crates/svgdom/native/Source/WebCore/rendering/RenderElementInlines.h`) tests only the x axis, on the old assumption that "clip" and "visible" always come with "clip" or "visible" on the other axis. It had to test both axes, or "overflow: clip scroll" and "overflow: clip hidden" stop being scroll containers for scrolling from script and for the layers that depend on it. It now does: `scrolls(overflowX) || scrolls(overflowY)`, with `scrolls` meaning "not `clip` and not `visible`". With the change the whole engine job passes (16 of 16 plumbing programs, 29 of 29 feature tests, no regression in either suite), and a page with a 100px box holding a 300px child paints the same pixels for "clip scroll" as for "hidden scroll", "scroll clip" as "scroll hidden", and "clip hidden" as "hidden" (the paint does not read the helper).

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
