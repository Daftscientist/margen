# CSS Text 4: word-space-transform

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-word-space-transform`. Rank 27 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 12 (12 WPT cases); the list is [tests/css-word-space-transform.txt](tests/css-word-space-transform.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The property is not in the list.

### Brief

1. Add word-space-transform (none | [ space | ideographic-space ] && auto-phrase?) and its computed value; parsing only.

### Done when

- every test of [tests/css-word-space-transform.txt](tests/css-word-space-transform.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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

The cause was right. 12 of 12 tests pass in the engine job.

- The specified value keeps the order the keywords were written in; the computed value writes `auto-phrase` last.
- Text layout does not transform spaces ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
