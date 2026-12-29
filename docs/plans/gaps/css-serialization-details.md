# Serialization details of five properties

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-serialization-details`. Rank 20 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 29 (29 WPT cases); the list is [tests/css-serialization-details.txt](tests/css-serialization-details.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle` |
| Effort estimate | 2 days |
| How sure the cause is | checked (test, failure line and engine code read) |

### Cause

Each of these differs in one way: list-style does not keep a repeated keyword ("outside outside") and writes "none" for the omitted parts of the computed value; grid-auto-flow prints "row dense" for "dense row"; grid-template drops the empty "[]" line names when it joins rows; font-feature-settings does not escape U+0022 and U+007D in a string as "\22" and "\7d"; filter: hue-rotate prints an angle converted from radians with six fractional digits where five significant digits are expected.

### Brief

1. One unit test and fix per item; the case lists are in the group file.

Note: Includes 5 list-style cases, 4 grid cases, 2 font-feature-settings cases and 1 filter case.

### Done when

- every test of [tests/css-serialization-details.txt](tests/css-serialization-details.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/StylePropertyShorthand.cpp`
- `crates/cssparse/native/Source/WebCore/css/CSSStringValue.cpp`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight package `cssom-live` owns part of the same paths; start after it merges or coordinate the paths

### Result (package `gap-selectors`, 2026-12-22)

Partly done: 9 of 29 pass, with changes in files outside the package's paths that came as a patch (`gap-selectors.needs-outside.patch`); in this branch alone none changes, so the list is whole.

The first triage's causes were right for some items and wrong for others. What was found:

| Case | Cause | State |
|---|---|---|
| `font-feature-settings: "\22\22\22\22"` (2 cases) | `CSSFontFeatureValue::customCSSText` wrote the four-letter tag between plain quotes, so a `"` in it was not escaped (the expected text is `"\"}/*"`; `\7d` is not escaped, the brief was wrong) | fixed by the patch (`CSSFontFeatureValue.cpp`, `serializeString`) |
| `grid-auto-flow: row dense` and `dense row` (2) | The shorthand-free value printed `row dense`; `row` is the default direction, so the expected text is `dense` | fixed by the patch (`CSSGridAutoFlow.h`) |
| `grid-template: "a" 10px [] [b] "b" 20px` (2) | The parser in `CSSPropertyParserCustom.h` merged the line names `[b]` into the track before it when the names before them were an empty `[]`, replacing the track size `10px` | fixed by the patch |
| `list-style: outside outside` (1) | `list-style-type` is the identifier `outside`, and the initial position was left out, so the text read back differently | fixed by the patch (`ShorthandSerializer.cpp`, `serializeListStyle`) |
| `animation-range: 0% 100%` and `entry normal` (2 of 3) | The end offset `100%` was written when it is the default, and the end `normal` was dropped after a start with a range name, where it is not the default; the third case is the computed value | fixed by the patch (`ShorthandSerializer.cpp`) |
| `list-style` computed value (4) | The computed value is not written by `ShorthandSerializer`; the computed-value code in `cssstyle` wrote every longhand | fixed (`cssstyle-complete`, 2026-12-29) |
| `animation-range` computed `entry normal` (1) | The same computed-value path | fixed (`cssstyle-complete`, 2026-12-29) |
| `text-decoration` in the web-animations tests (7) | An animation between two `currentcolor` wrote the colour that it resolved to | fixed (`cssstyle-complete`, 2026-12-29) |
| `mask` in the web-animations tests (7) | The computed shorthand is the full list of longhands (`url(..) 0% 0% / auto repeat border-box border-box add match-source`) | Fixed in the crate and the web API. The whole engine keeps the long text, which its check program `g4_p5_plumbing.cpp` asks for; the package `cssstyle-complete` reported the change to both |
| `filter: hue-rotate()` from `deg` to `rad` (1) | The interpolated angle prints `2869.788976deg` where `2869.79deg` is expected: number formatting of the interpolation result, not of the property | open |

Not as the brief says: `StylePropertyShorthand.cpp` and `CSSStringValue.cpp` hold none of these causes.
