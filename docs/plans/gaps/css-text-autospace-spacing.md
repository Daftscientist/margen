# CSS Text 4: text-autospace values, text-spacing and text-autospace-size

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-text-autospace-spacing`. Rank 7 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 79 (79 WPT cases); the list is [tests/css-text-autospace-spacing.txt](tests/css-text-autospace-spacing.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

text-autospace has the older grammar (its comment in CSSProperties.json says the spec grammar is wider), so punctuation, insert and replace are rejected and the initial value serializes as no-autospace; the shorthand text-spacing and the property text-autospace-size do not exist.

### Brief

1. Update the text-autospace grammar and initial value to the current spec; add text-spacing (shorthand of text-autospace and text-spacing-trim) and text-autospace-size.
2. Parsing, computed value and serialization only; the layout of the new values is a later item, recorded in docs/STUBS.md.

Note: text-spacing-trim itself is in settings-flags-off; text-spacing needs that flag too.

### Done when

- every test of [tests/css-text-autospace-spacing.txt](tests/css-text-autospace-spacing.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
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
