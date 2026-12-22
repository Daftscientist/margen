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

### Result (`gap-css-c`, 2026-12-22)

The cause was right. 30 of 30 tests pass in the engine job.

- `hyphenate-limit-lines` replaces `-webkit-hyphenate-limit-lines`, which stays as an alias, with the same storage and the same effect in line breaking. It takes an integer, where the old property took any number.
- `hyphenate-limit-chars` is new (`auto` or an integer, one to three values), written in the shortest form. Hyphenation reads the older `-webkit-hyphenate-limit-before` and `-after`, not this ([STUBS.md](../../STUBS.md#css-values-of-part-c-kept-for-the-computed-value-2026-12-22)).
- The value types, their storage and their conversions are outside the package's paths; they came as the package's needs-outside patch.
