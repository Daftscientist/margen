# CSS Text 4: hyphenate-limit-chars and hyphenate-limit-lines

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-hyphenate-limits`. Rank 18 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 30 (30 WPT cases); the list is [tests/css-hyphenate-limits.txt](tests/css-hyphenate-limits.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The standard properties are not in the list; only the -webkit- prefixed forms exist.

### Brief

1. Add hyphenate-limit-chars (three-value grammar with auto) and hyphenate-limit-lines (integer or no-limit), mapped onto the existing hyphenation limit fields of the style.

Note: English text is hyphenated since [group 66](lt-hyphenation.md#result); the limits can be tested with it. Other languages are not hyphenated.

### Done when

- every test of [tests/css-hyphenate-limits.txt](tests/css-hyphenate-limits.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
