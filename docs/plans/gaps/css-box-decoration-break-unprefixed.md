# Unprefixed box-decoration-break

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-box-decoration-break-unprefixed`. Rank 22 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 WPT cases); the list is [tests/css-box-decoration-break-unprefixed.txt](tests/css-box-decoration-break-unprefixed.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 0.5 days |
| Status | done (2026-12-22, `gap-css-e`): 7 of 7 pass in the engine job |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The standard name is missing; WebKit knows only the prefixed property.

### Brief

1. Add box-decoration-break as the name of the same property (alias) and accept it in animations.

Note: All 7 cases are in the web-animations animation-types tests.

### Result

`box-decoration-break` is the property and `-webkit-box-decoration-break` is an alias of it: both names set one value, and a block is written out with the standard name. Layout and painting are WebKit's and did not change.

### Done when

- every test of [tests/css-box-decoration-break-unprefixed.txt](tests/css-box-decoration-break-unprefixed.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
