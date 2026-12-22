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

### Result (`gap-css-b`, 2026-12-22)

The cause was right. 92 of the 106 tests pass in the engine job; the 14 that fail moved to [grid-lanes-intrinsic-auto-repeat-count](grid-lanes-intrinsic-auto-repeat-count.md). 15 grid lanes reftests under `css/css-grid/grid-lanes/track-sizing/auto-repeat/intrinsic-auto-repeat/`, enrolled after the triage, pass as well, now that their track lists parse.

- **Parser.** `consumeGridTrackOrFixedOrAutoRepeat` takes the CSS Grid 3 form of `<auto-repeat>` when grid lanes are on (`gridLanesEnabled`, on in Margen): its tracks may be `auto`, `min-content`, `max-content`, `fit-content()` and `minmax()` of those, never with a flexible part (`1fr` and `minmax(auto, 1fr)` stay invalid). The tracks outside the repeat must still be fixed sizes, as in `<auto-track-list>`.
- **Computed value.** Grid 3 says how many times such a repeat repeats only in a grid lanes container. On any other element the track list computes to `none`, which is what the `-nogrid` tests expect and keeps intrinsic repeats out of regular grid layout, which counts repetitions from fixed sizes. This is a custom builder for `grid-template-columns` and `grid-template-rows` in `StyleBuilderCustom.h` that reads the display already applied (display is a high-priority property).
- **Layout.** In a grid lanes container an intrinsic repeat is laid out once (one repetition): the repetition count (`RenderGrid::computeAutoRepeatTracksCount`) is worked out from fixed track sizes and does not size intrinsic tracks from the items. That is right for an empty container (the 24 `-computed` cases pass) and wrong when items give the tracks a size, which is the new group.

Still failing, all in `grid-template-columns-intrinsic-auto-repeat-computed-withcontent.tentative.html` and its `-rows` twin (7 cases each): for example `repeat(auto-fill, auto)` computes to "300px" where "30px" ten times is expected.
