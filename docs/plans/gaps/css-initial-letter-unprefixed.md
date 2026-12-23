# Unprefixed initial-letter

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-initial-letter-unprefixed`. Rank 24 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 7 (7 WPT cases); the list is [tests/css-initial-letter-unprefixed.txt](tests/css-initial-letter-unprefixed.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 0.5 days |
| Status | done (2026-12-22, `gap-css-e`): 7 of 7 pass in the engine job |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

The standard name is missing.

### Brief

1. Alias initial-letter to the prefixed property; keep animation of the pair "1 2" to "3 4" discrete as the tests expect.

Note: 7 cases, all in web-animations animation-types.

### Result

`initial-letter` is the property and `-webkit-initial-letter` is an alias of it. It reads `normal`, a number from 1, or that and a whole number from 1, as the standard says; WebKit reads any two numbers from 0. The `drop` and `raise` keywords of the draft are not read ([STUBS.md](../../STUBS.md#renamed-properties-and-second-values-2026-12-22)).

### Done when

- every test of [tests/css-initial-letter-unprefixed.txt](tests/css-initial-letter-unprefixed.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `webkit/Source/WebCore/css/CSSProperties.json`
- the generated tables in `crates/cssparse/native/generated/` by regenerating them with `webkit/Source/WebCore/css/scripts/process-css-properties.py`, in one separate final commit titled "regen: ..."
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
