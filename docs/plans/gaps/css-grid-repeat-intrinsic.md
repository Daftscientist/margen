# grid-template-columns and -rows: repeat(auto-fill | auto-fit) with intrinsic track sizes

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-grid-repeat-intrinsic`. Rank 4 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 106 (106 WPT cases); the list is [tests/css-grid-repeat-intrinsic.txt](tests/css-grid-repeat-intrinsic.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 2 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

An auto-fill or auto-fit repeat whose track list contains min-content, max-content, auto or fit-content() sizes (for example repeat(auto-fill, minmax(min-content, max-content))) is rejected by the track-list parser, which only allows fixed sizes there.

### Brief

1. Relax the auto-repeat check to the current CSS Grid grammar and serialize the computed value (on a non-grid element, with and without content).
2. Check grid layout of an intrinsic auto-repeat (how many repetitions); the tests here are parse and computed value only, so layout may follow in a later change.

Note: All 106 cases are in css/css-grid/parsing, files marked tentative in the WPT names.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/css-grid-repeat-intrinsic.txt](tests/css-grid-repeat-intrinsic.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Grid.cpp`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- `webkit/Source/WebCore/css/CSSProperties.json`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths
