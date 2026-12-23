# background-clip: border-area

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-background-clip-border-area`. Rank 47 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 WPT cases); the list is [tests/css-background-clip-border-area.txt](tests/css-background-clip-border-area.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `paintlist` |
| Effort estimate | 1.5 days |
| Status | done (2026-12-22, `gap-css-e`): 7 of 7 pass in the engine job |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The keyword border-area (a clip to the border ring) is read alone, and rejected when it is combined with text.

### Brief

1. Add border-area to the keyword set and the computed value; painting it needs a border-ring clip in the background painter (record in docs/STUBS.md if later).

### Result

`border-area` alone was already read; the pair with `text` was not. `background-clip` and the `background` shorthand now take `border-area text` in either order and write it as `border-area text`. It is one more value of `FillBox`, `BorderAreaText`.

Painting it, through a mask that is the union of the border strokes and the text, comes with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`). Without the patch such a layer is not clipped to the border and the text; it fills the border box, with square corners also where `border-radius` is set, and an earlier `background-clip` that served as a fallback no longer applies ([STUBS.md](../../STUBS.md)).

### Done when

- every test of [tests/css-background-clip-border-area.txt](tests/css-background-clip-border-area.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
