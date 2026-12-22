# CSS Text 4: text-align-all and text-align: justify-all

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-align-all`. Rank 33 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 8 (8 WPT cases); the list is [tests/css-text-align-all.txt](tests/css-text-align-all.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 1 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

text-align-all is not in the list and text-align does not accept justify-all.

### Brief

1. Add text-align-all as the longhand of text-align and accept justify-all.

### Done when

- every test of [tests/css-text-align-all.txt](tests/css-text-align-all.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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

The cause was right. 8 of 8 tests pass in the engine job.

- WebKit's `text-align` longhand is what CSS Text 4 calls `text-align-all`, so `text-align-all` is a shorthand of it. A declaration of either name serializes as `text-align` in `cssText`.
- `text-align: justify-all` parses and computes to `justify`; it does not set `text-align-last` ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
