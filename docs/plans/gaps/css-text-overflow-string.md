# text-overflow with a string value

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-overflow-string`. Rank 56 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 (6 WPT cases); the list is [tests/css-text-overflow-string.txt](tests/css-text-overflow-string.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 2 days |
| Status | done (2026-12-22, `gap-css-e`): 6 of 6 pass in the engine job with the package's patch to files outside its paths (`gap-css-e.needs-outside.patch`); without it none changes |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

text-overflow takes only clip and ellipsis; the string form ("-", "") and the two-value form are rejected.

### Brief

1. Accept &lt;string>, store it, and use it as the ellipsis string in line layout.

Note: 6 cases (3 valid, 3 computed). The LayoutTests about ellipsis are in lt-text-overflow.

### Result

- `text-overflow` takes a string, and line layout uses it in place of the "…". Forced line breaks in the string are collapsed to a space, for `block-ellipsis` too. The code is WebKit's later work, listed in [DECISIONS.md](../../DECISIONS.md#2026-12-22-second-names-second-colours-and-a-size-that-is-not-the-page-size-gap-css-e).
- Input fields keep the string of the field for their text and their placeholder.
- The two-value form is still rejected ([STUBS.md](../../STUBS.md#renamed-properties-and-second-values-2026-12-22) once the patch is in). No test of the group has it.

### Done when

- every test of [tests/css-text-overflow-string.txt](tests/css-text-overflow-string.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Overflow.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths
