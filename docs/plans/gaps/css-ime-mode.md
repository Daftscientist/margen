# ime-mode

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-ime-mode`. Rank 23 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 WPT cases); the list is [tests/css-ime-mode.txt](tests/css-ime-mode.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 0.5 days |
| Status | done (2026-12-22, `gap-css-e`): 7 of 7 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`); without it none changes |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The legacy property ime-mode is not in the list, and the animation tests list it.

### Brief

1. Add the property (auto | normal | active | inactive | disabled) with no behaviour; record in docs/STUBS.md that it has no effect.

Note: 7 cases, all in web-animations animation-types.

### Result

`ime-mode` is stored and computed, and animates discretely. Nothing reads it: no input method is told about it ([STUBS.md](../../STUBS.md#renamed-properties-and-second-values-2026-12-22) once the patch is in). The patch holds the storage, which is in the style data headers of `svgdom`.

### Done when

- every test of [tests/css-ime-mode.txt](tests/css-ime-mode.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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
