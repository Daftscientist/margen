# display: run-in

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-display-run-in`. Rank 12 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 54 (54 WPT cases); the list is [tests/display-run-in.txt](tests/display-run-in.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

WebKit removed run-in, so the keyword is unknown; the tests only need it to parse and to serialize as a computed value, alone and combined with flow, flow-root, list-item, flex, grid, table and ruby.

### Brief

1. Add run-in to the display grammar and keywords and keep it as a computed value.
2. Lay it out as block (the other engines that accept it do the same); record the deliberate scope in docs/STUBS.md.

Note: Depends on display-list-item-keywords and display-ruby (in settings-flags-off) for the combined values.

### Done when

- every test of [tests/display-run-in.txt](tests/display-run-in.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Display.cpp`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/cssstyle/native/Source/WebCore/style/StyleBuilderCustom.h`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (`gap-css-b`, 2026-12-22)

The cause was right. All 54 tests pass in the engine job.

- `run-in` is a keyword again (`CSSValueKeywords.in`), and no longer marked removed in `CSSProperties.json`.
- The parser takes it as a `<display-outside>`, alone and with any `<display-inside>` or `list-item`; "run-in flow" is written `run-in`.
- The computed value keeps it as `DisplayFlag::RunIn` next to the block-level type of the same inside keyword ("run-in flex" is laid out as `flex`, "run-in" as `block`), and blockification drops it. Layout never sees run-in: it is laid out as block. See [STUBS.md](../../STUBS.md#css-values-kept-for-the-computed-value-only-2026-12-22).
