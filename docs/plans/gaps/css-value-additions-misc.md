# Four small value additions: opacity: auto, outline-color: auto, word-break: auto-phrase and manual, cursor with gradients

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-value-additions-misc`. Rank 49 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 9 (9 WPT cases); the list is [tests/css-value-additions-misc.txt](tests/css-value-additions-misc.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Each of the four properties lacks one newer value the tests set: opacity: auto (tentative), outline-color: auto, word-break: auto-phrase and manual, and cursor with a gradient image.

### Brief

1. Add the four values with their computed forms; none needs new behaviour in layout or paint except auto-phrase (phrase boundaries), which stays parse-only and goes in docs/STUBS.md.

### Done when

- every test of [tests/css-value-additions-misc.txt](tests/css-value-additions-misc.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Primitives.cpp`
- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+UI.cpp`
- `webkit/Source/WebCore/css/CSSProperties.json`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
