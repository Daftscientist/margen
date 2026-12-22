# Computed values that keep a keyword or an angle

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-computed-value-keywords`. Rank 39 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 6 of the 9 first listed (9 WPT cases); the list is [tests/css-computed-value-keywords.txt](tests/css-computed-value-keywords.txt) |
| First goal (stage) | style |
| Crates | `cssstyle`, `cssparse`, `fontcore`, `boxlayout` |
| Effort estimate | 1.5 days |
| How sure the cause is | checked (test, failure line and engine code read; the first reading of the cause was wrong, see Cause) |

### Cause

The group held nine cases and the first reading of the cause was wrong for all of them: none is a fault of the style extractor or builder. Read in the engine job (failure lines in brackets) and in the code, the nine split three ways.

- **font-size-adjust with from-font (3 cases) is not a computed-value fault.** The tests expect `from-font` to compute to the number read from the metrics of a web font (`ahem-ex-500.otf`, with an ex-height and cap-height of 0.5em): "0.5", "0.5" and "cap-height 0.5". The engine reports "0.536", "0.536" and "cap-height 0.714", the metrics of the default font, because `margen_wpt` never loads the web font (no resource loader, so the family falls back; [STUBS.md](../../STUBS.md), "Loads started by style"). [computed "0.536", expected "0.5"] Moved to [wpt-web-font-in-runner](wpt-web-font-in-runner.md). The three cases are not "ic-height from-font", which passes because that metric falls back to 1em.
- **background-position-x and -y with a lone x-start, x-end, y-start or y-end (4 cases) contradict the same file.** The tests expect the keyword kept ("x-start") when it is the only value, and the line a few lines below expects `0.5em, x-start, x-end` to compute to "20px, 0%, 100%", which the engine passes. A computed value that keeps a keyword alone and resolves it in a list is not a rule any implementation could follow, and the list is what the specification's own examples show. [computed "0%", expected "x-start"] The engine resolves the keyword to a physical offset at computed-value time ([DECISIONS.md](../../DECISIONS.md#2026-12-22-overflow-clip-stays-clip-next-to-a-scrolling-axis-and-what-three-computed-value-groups-turned-out-to-be-gap-style-builder)); the four cases stay failing and are the test file's inconsistency, not the engine's.
- **font-style: oblique 14deg (1 case) and text-align-last: match-parent (1 case) need a value type that remembers what was written.** Both are real differences from the specification, and each sits in files this package may not edit:
  - `font-style`: the computed value is "oblique" plus the angle if one was given. `Style::FontStyle` stores an axis and a slope, and `oblique` is the slope 14deg, so `oblique` and `oblique 14deg` are the same value; `CSSValueCreation<FontStyle>` (`StyleFontStyle+Conversion.cpp`) prints both as "oblique". [computed "oblique", expected "oblique 14deg"]
  - `text-align-last`: the computed value is the keyword as specified. `CSSValueConversion<TextAlignLast>` (`crates/cssstyle/native/Source/WebCore/style/values/text/StyleTextAlignLast.cpp`) resolves `match-parent` against the parent when the style is built, as it does for `text-align` (where the tests expect the resolved value). [computed "auto", expected "match-parent"]

### Brief

1. **font-style.** Keep whether the angle was written: a flag next to the slope in `Style::FontStyle` (`crates/cssparse/native/Source/WebCore/style/values/fonts/StyleFontStyle.h`) and in the font description's style fields (`fontcore`), set by the angle form of the conversion and read by `CSSValueCreation<FontStyle>`. Only the extracted value changes; font selection reads the slope as before, so an explicit 14deg matches the same faces as `oblique`.
2. **text-align-last.** Add `MatchParent` to `Style::TextAlignLast` (`StyleTextAlignLast.h`, and the keyword mapping in `StyleKeyword+Mappings.h`, both in `cssparse`); make `CSSValueConversion<TextAlignLast>` return it unresolved; resolve it where line layout reads the value, against the parent box's resolved value (start and end become left and right by the parent's direction, as the code in the conversion does today). The three readers are `InlineFormattingUtils.cpp`, `InlineLineBuilder.cpp` and `TextOnlySimpleLineBuilder.cpp` in `crates/boxlayout/native/Source/WebCore/layout/formattingContexts/inline/`; a helper that returns the used value keeps them from each repeating the walk.
3. The four background-position cases need no engine change (above); if upstream corrects the file, the list case is the one to keep.

Note: 9 cases at the start: font-size-adjust 3, font-style 1, background-position-x/y 4, text-align-last 1. 6 remain in this group.

### Result

Not changed: the nine cases are not in the files this package owned (`StyleBuilderCustom.h`, `StyleAdjuster.cpp`), and the extractor, which the first brief named, is not involved. Moved: 3 cases to [wpt-web-font-in-runner](wpt-web-font-in-runner.md). Open: 6 (4 background-position cases that contradict their own file, and the two keyword cases written out in the brief). A cssstyle test pins the list case that the background-position decision rests on.

### Done when

- every test of [tests/css-computed-value-keywords.txt](tests/css-computed-value-keywords.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/style/values/fonts/StyleFontStyle.h`, `crates/cssstyle/native/Source/WebCore/style/conversion/StyleFontStyle+Conversion.cpp` and the font description in `fontcore`
- `crates/cssparse/native/Source/WebCore/style/values/text/StyleTextAlignLast.h`, `crates/cssparse/native/Source/WebCore/style/values/primitives/StyleKeyword+Mappings.h`, `crates/cssstyle/native/Source/WebCore/style/values/text/StyleTextAlignLast.cpp` and the three line-layout readers named above
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths
