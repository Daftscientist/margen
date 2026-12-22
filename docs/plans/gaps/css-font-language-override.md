# font-language-override

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-font-language-override`. Rank 14 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 21 (21 WPT cases); the list is [tests/css-font-language-override.txt](tests/css-font-language-override.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `textshape` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The property is not in the list.

### Brief

1. Add font-language-override (normal | &lt;string>) with its discrete animation; applying the language tag to shaping is a later step (docs/STUBS.md).

Note: 14 parsing and computed cases plus 7 animation-types cases.

### Done when

- every test of [tests/css-font-language-override.txt](tests/css-font-language-override.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `fonts-determinism` own part of the same paths; start after they merge or coordinate the paths
