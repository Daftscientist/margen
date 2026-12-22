# SVG pathLength as a CSS property

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-svg-path-length`. Rank 42 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/svg-path-length.txt](tests/svg-path-length.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `svgdom` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

path-length is not a CSS property in this tree (only the pathLength attribute exists), so a keyframe on it is dropped.

### Brief

1. Add path-length (&lt;number> | none) as a presentation property that drives the pathLength attribute.

Note: 6 cases, all in web-animations animation-types.

### Done when

- every test of [tests/svg-path-length.txt](tests/svg-path-length.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `svg-render` own part of the same paths; start after they merge or coordinate the paths
