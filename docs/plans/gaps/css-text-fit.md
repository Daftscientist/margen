# CSS Fonts 5: text-fit

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-fit`. Rank 25 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 20 (20 WPT cases); the list is [tests/css-text-fit.txt](tests/css-text-fit.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

text-fit is not in the list.

### Brief

1. Add text-fit (none | [ grow | shrink ] [ consistent | per-line | per-line-all ]? &lt;percentage>?) as computed value only; fitting text is a later step (docs/STUBS.md).

### Done when

- every test of [tests/css-text-fit.txt](tests/css-text-fit.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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

- `text-fit` is stored as `Style::TextFit` (`StyleTextFit.h`): the direction, the way lines share a size, and the percentage limit.
- Text is not fitted to its line ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
