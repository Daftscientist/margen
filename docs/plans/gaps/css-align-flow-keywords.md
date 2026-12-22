# CSS Align 3: flow-start and flow-end replace flex-start and flex-end in the spec text

A package brief from the [conformance gap list](../conformance-gaps.md). Package id: `gap-css-align-flow-keywords`. Rank 5 of 89 by tests fixed per day of effort.

| | |
|---|---|
| Tests in this group | 103 (103 WPT cases); the list is [tests/css-align-flow-keywords.txt](tests/css-align-flow-keywords.txt) |
| First goal (stage) | style |
| Crates | `cssparse`, `cssstyle`, `boxlayout` |
| Effort estimate | 2.5 days |
| How sure the cause is | probable (test and failure line read; engine code not traced to the line) |

### Cause

The tests use the keywords flow-start and flow-end (unknown here) and expect flex-start/flex-end to serialize as flow-start/flow-end; the engine keeps flex-start and flex-end.

### Brief

1. Add flow-start and flow-end to the self-position and content-position grammars with the CSS Align 3 meaning (start/end of the flow, which in a flex container follows the main axis) and keep flex-start/flex-end as the aliases that serialize to them.
2. Check layout in flexbox, grid and block: flow-start behaves as start in block and grid containers.

Note: 103 cases of 3 shapes: 61 use flow-* in the value, 42 use flex-* and expect it to serialize as flow-*; 21 of these are the animation-types cases for align-content, align-items and align-self. Check this group against the version of the specification the tests follow before building it: the expected behaviour changed more than once.

Start by running the tests of this group in the engine job (`scripts/margen-engine --steps build,wpt,layouttests`) and reading the first failure line of three of them, to confirm the cause above before you change code.

### Done when

- every test of [tests/css-align-flow-keywords.txt](tests/css-align-flow-keywords.txt) passes in the engine job, or the ones that still fail are named in this file with the failure line and moved to the group that owns their new cause
- no regression against `tests/wpt/baseline.tsv` and the LayoutTests baseline; the baselines are updated the way the area's README says
- `margen-build` of the touched crates is green
- the crate's plan and README, `docs/STUBS.md` and `docs/DECISIONS.md` say exactly what works and what does not after this change; `scripts/check-doc-links.py` passes

### May edit

- `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`
- `webkit/Source/WebCore/css/CSSValueKeywords.in`
- `crates/cssstyle/native/Source/WebCore/style/StyleExtractorCustom.h`
- `webkit/Source/WebCore/css/CSSProperties.json`
- tests next to the code you change, and this brief if the cause turns out to be different

### Read only

- [the conformance gap list](../conformance-gaps.md), the engine result in `build/.margen-engine/result/` and `docs/ARCHITECTURE.md`
- the in-flight packages `cssom-live`, `boxlayout-2 and g5-modern` own part of the same paths; start after they merge or coordinate the paths

### Result (package `gap-css-a`, 2026-12-22)

Done. The cause was confirmed in the tests (`css/css-align/parsing/*`, `web-animations/.../property-list.js` at the pinned WPT revision): `flow-start` and `flow-end` are in `<self-position>` and `<content-position>`; a specified `flex-start` keeps its spelling, and its computed value is `flow-start`. So the two pairs are the same computed value, and the engine stores both as the existing `FlexStart` and `FlexEnd` kinds and serializes them as `flow-start` and `flow-end`. Layout is unchanged: `flex-start` already behaves as `start` outside a flex container, which is what `flow-start` means.

The change is in:

- `webkit/Source/WebCore/css/CSSValueKeywords.in` (the two keywords) and `webkit/Source/WebCore/css/CSSProperties.json` (the values lists);
- the parser, `crates/cssparse/native/Source/WebCore/css/parser/CSSPropertyParserConsumer+Align.cpp`, for the six properties (and so the three `place-*` shorthands);
- the six value types, which serialize `flow-start` and `flow-end` and take them as constructors: `crates/cssparse/native/Source/WebCore/style/values/align/StyleAlignContent.h`, `StyleJustifyContent.h`, `StyleAlignItems.h`, `StyleJustifyItems.h`, `crates/svgdom/native/Source/WebCore/style/values/align/StyleAlignSelf.h` and `StyleJustifySelf.h`;
- the conversions in `crates/cssstyle/native/Source/WebCore/style/conversion/` (align-content, justify-content, align-items, justify-items) and in `StyleAlignSelf.cpp` and `StyleJustifySelf.cpp`, and the position-try flip of `align-self` and `justify-self` in `crates/cssstyle/native/Source/WebCore/style/AnchorPositionEvaluator.cpp`.

`StyleExtractorCustom.h`, named by the brief, needed no change: the computed value is serialized from the value types. The files outside the package's paths came to the hub as a patch (`gap-css-a.needs-outside.patch`).

Measured gain: 103 of 103 tests pass, no regression.
