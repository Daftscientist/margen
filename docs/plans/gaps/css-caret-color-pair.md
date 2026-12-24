# caret-color with two colours

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-caret-color-pair`. Rank 48 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 WPT cases); the list is [tests/css-caret-color-pair.txt](tests/css-caret-color-pair.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1.5 days |
| Status | done (2026-12-22, `gap-css-e`): 7 of 7 pass in the engine job |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

caret-color takes one colour; the current spec allows two (the second for the text under an inserted caret) and the tests set pairs such as "red transparent" and "currentcolor auto".

### Brief

1. Extend the grammar and the computed value to a pair; painting the second colour can follow.

### Result

`caret-color` takes `auto`, or a colour with an optional second value that is `auto` or a colour, as `caret-color-valid.html` and `caret-color-invalid.html` ask. A second `auto` is dropped from the computed value; a second colour is kept, inherited and blended in an animation. It is not painted: the engine draws a bar caret only, which covers no text ([STUBS.md](../../STUBS.md#renamed-properties-and-second-values-2026-12-22)).

### Done when

- every test of [tests/css-caret-color-pair.txt](tests/css-caret-color-pair.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
