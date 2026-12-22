# CSS Multicol 2: column-height and column-wrap

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-multicol-height-wrap`. Rank 28 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 20 (20 WPT cases); the list is [tests/css-multicol-height-wrap.txt](tests/css-multicol-height-wrap.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Neither property is in the WebKit 2.54.3 property list, so the animation tests find an empty computed value.

### Brief

1. Add both properties (column-height: auto | &lt;length [0,inf]>, column-wrap: auto | nowrap | wrap) with interpolation of the length.
2. Multicolumn layout with a fixed column height is a separate feature; record it in docs/STUBS.md.

Note: All 20 cases are in web-animations animation-types (interpolation, accumulation, addition).

### Done when

- every test of [tests/css-multicol-height-wrap.txt](tests/css-multicol-height-wrap.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 20 of 20 tests pass in the engine job.

- `column-height` interpolates as a length, `column-wrap` discretely; both are stored with the other multicolumn properties.
- Multicolumn layout does not read them ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
